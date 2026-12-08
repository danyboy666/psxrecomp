#!/usr/bin/env python3
"""Compile the runtime's roster helpers and check the folder-based rules.

Covers the regression where a .cue beside its .iso (or beside redump track
files) counted as two roster entries, and the fix that builds the roster from
the folder of the disc the player launched instead of only disc/.
"""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile


def extract(text, start_marker):
    start = text.index(start_marker)
    end = text.index('\n}\n', start) + 3
    return text[start:end]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--compiler', default=os.environ.get('CXX', 'c++'))
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    text = (root / 'src/main.cpp').read_text(encoding='utf-8')

    pieces = [
        extract(text, 'static std::string lower_ascii(std::string v) {'),
        extract(text, 'static bool is_disc_image_name('),
        extract(text, 'static std::vector<std::filesystem::path> scan_disc_folder('),
        extract(text, 'static bool disc_path_same('),
    ]
    # build_disc_roster calls disc_folder_candidates(); the harness supplies a
    # stub that points at one synthetic disc/ directory.
    roster_fn = extract(
        text, 'static std::vector<std::filesystem::path> build_disc_roster(')

    harness = '''
#include <algorithm>
#include <cctype>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include "cue_sheet.h"

''' + '\n'.join(pieces) + '''
static std::filesystem::path g_disc_folder;

static std::vector<std::filesystem::path> disc_folder_candidates(const char*) {
    if (g_disc_folder.empty()) return {};
    return {g_disc_folder};
}

''' + roster_fn + '''
static void touch(const std::filesystem::path& p, const char* text = "x") {
    std::filesystem::create_directories(p.parent_path());
    std::FILE* f = std::fopen(p.string().c_str(), "wb");
    std::fputs(text, f);
    std::fclose(f);
}

static std::string names(const std::vector<std::filesystem::path>& v) {
    std::string out;
    for (const auto& p : v) {
        if (!out.empty()) out += ",";
        out += p.filename().string();
    }
    return out;
}

static int failures = 0;
static void check(bool ok, const std::string& what, const std::string& got) {
    if (!ok) {
        std::cout << "FAIL: " << what << " -> " << got << "\\n";
        failures++;
    }
}

int main(int argc, char** argv) {
    if (argc < 2) return 2;
    const std::filesystem::path base(argv[1]);

    const auto a = base / "A";
    std::filesystem::create_directories(a);
    touch(a / "Disc 1.iso");
    touch(a / "Disc 1.cue",
          "FILE \\"Disc 1.iso\\" BINARY\\n TRACK 01 MODE2/2352\\n INDEX 01 00:00:00\\n");
    touch(a / "Disc 2.iso");
    touch(a / "Disc 2.cue",
          "FILE \\"Disc 2.iso\\" BINARY\\n TRACK 01 MODE2/2352\\n INDEX 01 00:00:00\\n");

    auto scan_a = scan_disc_folder(a);
    check(scan_a.size() == 2, "cue+iso collapse to one entry per disc",
          names(scan_a));
    check(scan_a.size() == 2 && scan_a[0].extension() == ".cue",
          "cue is kept rather than its payload", names(scan_a));

    const auto b = base / "B";
    std::filesystem::create_directories(b);
    touch(b / "Game (Track 1).bin");
    touch(b / "Game (Track 2).bin");
    touch(b / "Game.cue",
          "FILE \\"Game (Track 1).bin\\" BINARY\\n TRACK 01 MODE2/2352\\n"
          " INDEX 01 00:00:00\\n"
          "FILE \\"Game (Track 2).bin\\" BINARY\\n TRACK 02 AUDIO\\n"
          " INDEX 01 00:00:00\\n");
    auto scan_b = scan_disc_folder(b);
    check(scan_b.size() == 1, "multi-track redump cue is one disc", names(scan_b));

    const auto c = base / "C";
    std::filesystem::create_directories(c);
    touch(c / "Alpha.iso");
    touch(c / "Beta.iso");
    touch(c / "Loose.bin");
    auto scan_c = scan_disc_folder(c);
    check(scan_c.size() == 3, "lone images are kept", names(scan_c));

    const auto d = base / "D";
    std::filesystem::create_directories(d);
    touch(d / "Broken.cue", "FILE \\"missing.bin\\" BINARY\\n");
    touch(d / "Broken.bin");
    auto scan_d = scan_disc_folder(d);
    check(scan_d.size() == 2,
          "broken cue does not hide a usable image", names(scan_d));

    /* Roster: the launched disc's own folder wins over disc/. */
    g_disc_folder = c;
    auto roster_a = build_disc_roster({}, a / "Disc 1.cue", argv[0]);
    check(roster_a.size() == 2,
          "roster comes from the launched disc's folder", names(roster_a));

    /* Roster: explicit game.toml list is used verbatim. */
    std::vector<std::filesystem::path> explicit_list{a / "Disc 2.cue"};
    auto roster_b = build_disc_roster(explicit_list, a / "Disc 1.cue", argv[0]);
    check(roster_b == explicit_list, "explicit roster wins", names(roster_b));

    /* Roster: a lone image beside the boot disc still merges with disc/. */
    g_disc_folder = c;
    auto roster_c = build_disc_roster({}, b / "Game.cue", argv[0]);
    check(roster_c.size() == 4,
          "lone boot-folder image merges with the disc/ set", names(roster_c));
    check(!roster_c.empty() && roster_c[0].filename() == "Game.cue",
          "boot-folder image sorts first", names(roster_c));

    if (failures) {
        std::cout << failures << " roster case(s) failed\\n";
        return 1;
    }
    std::cout << "disc roster: all cases passed\\n";
    return 0;
}
'''

    with tempfile.TemporaryDirectory(prefix='disc roster ') as tmp:
        work = Path(tmp)
        source = work / 'probe.cpp'
        source.write_text(harness, encoding='utf-8')
        program = work / 'probe'
        include = root / 'include'
        host_include = root.parent / 'recompiler' / 'include'
        cue = root / 'src/cue_sheet.cpp'
        cmd = [args.compiler, '-std=c++17', '-O0', '-I', str(include),
               '-I', str(host_include),
               str(source), str(cue), '-o', str(program)]
        subprocess.run(cmd, check=True)
        result = subprocess.run([str(program), str(work)],
                                text=True, capture_output=True)
        print(result.stdout.strip())
        if result.stderr.strip():
            print(result.stderr.strip())
        if result.returncode != 0:
            raise SystemExit(result.returncode)


if __name__ == '__main__':
    main()
