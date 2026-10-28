/* menu_cover.cpp -- decode the optional user-supplied cover art for the
 * in-game menu. BYOD: the image is not shipped; drop
 * assets/menu/cover.(png|jpg) next to the executable.
 * stb_image's implementation (PNG/JPEG, no stdio) lives in psx_window_icon.cpp,
 * so the file is read here and decoded from memory. */
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "../third_party/stb_image.h"

extern "C" int psx_menu_cover_load(const char* path, unsigned char** out,
                                   int* w, int* h) {
    if (!path || !out || !w || !h) return 0;
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
    long n = ftell(f);
    if (n <= 0) { fclose(f); return 0; }
    if (fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
    std::vector<unsigned char> buf((size_t)n);
    size_t rd = fread(buf.data(), 1, buf.size(), f);
    fclose(f);
    if (rd != buf.size()) return 0;
    int channels = 0;
    unsigned char* pixels = stbi_load_from_memory(
        buf.data(), (int)buf.size(), w, h, &channels, 4);
    if (!pixels) return 0;
    *out = pixels;
    return 1;
}
