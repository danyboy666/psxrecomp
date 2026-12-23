#ifndef PSX_SHORTCUT_MENU_H
#define PSX_SHORTCUT_MENU_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* In-game shortcut menu (host-drawn, full-screen, composited like the
 * save-state browser).
 *
 * The module is a generic list renderer styled after danyboy666/Modern-UI:
 * a left navigation sidebar (categories) plus a content panel whose rows the
 * host builds for the current page. The host owns the page graph and actions;
 * the module tracks the selection and draws. */

/* Pages (host-defined ids; the module only stores one). */
enum {
    PSM_PAGE_ROOT = 0,      /* unused in the sidebar layout */
    PSM_PAGE_GAME,
    PSM_PAGE_PERF,
    PSM_PAGE_MEMCARDS,
    PSM_PAGE_VIDEO,
    PSM_PAGE_CONTROLLER,
    PSM_PAGE_KEYS,
    PSM_PAGE_PADKEYS
};

/* Actions. PSM_ACT_NONE marks a non-selectable info row. */
enum {
    PSM_ACT_NONE = 0,
    PSM_ACT_PAGE_GAME,
    PSM_ACT_PAGE_VIDEO,
    PSM_ACT_PAGE_CONTROLLER,
    PSM_ACT_BACK,
    /* game page */
    PSM_ACT_QUICK_SAVE,
    PSM_ACT_QUICK_LOAD,
    PSM_ACT_SAVE_MENU,
    PSM_ACT_MEMCARDS,
    PSM_ACT_EXT_LOAD,
    PSM_ACT_DISC,
    PSM_ACT_DISC_LOAD,   /* pick a disc image from anywhere on disk */
    PSM_ACT_BIOS,        /* switch OpenBIOS <-> retail dump (restart) */
    PSM_ACT_PAGE_PERF,
    PSM_ACT_QUIT,
    /* performance page */
    PSM_ACT_P_FASTLOAD,
    PSM_ACT_P_CDSPEED,
    PSM_ACT_P_IDLESKIP,
    PSM_ACT_P_RT,
    /* memory-card page */
    PSM_ACT_MC_FORMAT1,
    PSM_ACT_MC_FORMAT2,
    PSM_ACT_MC_CARD1,
    PSM_ACT_MC_SAVE1,
    PSM_ACT_MC_EXPORT1,
    PSM_ACT_MC_CARD2,
    PSM_ACT_MC_SAVE2,
    PSM_ACT_MC_EXPORT2,
    /* video page */
    PSM_ACT_V_MODE,
    PSM_ACT_V_FMV,
    PSM_ACT_V_FULLSCREEN,
    PSM_ACT_V_ASPECT,
    PSM_ACT_V_INTERNAL,
    PSM_ACT_V_DYNRES,
    PSM_ACT_V_TEXFILTER,
    PSM_ACT_V_AA,
    PSM_ACT_V_FMVFILTER,
    PSM_ACT_V_FMVCHROMA,
    PSM_ACT_V_SCANLINES,
    PSM_ACT_V_DITHER,
    PSM_ACT_V_BLOOM,
    PSM_ACT_V_LOD,
    PSM_ACT_V_ANISO,
    PSM_ACT_V_ACCURATE,
    PSM_ACT_V_PGXP_TEX,
    PSM_ACT_V_PGXP_DEPTH,
    PSM_ACT_V_PGXP_COLOR,
    PSM_ACT_V_FRAMEGEN,
    PSM_ACT_V_PRESENT_LINEAR,
    PSM_ACT_V_RESTART,
    PSM_ACT_V_RESTORE,
    /* controller page */
    PSM_ACT_C_P1_DEVICE,
    PSM_ACT_C_P2_DEVICE,
    PSM_ACT_C_P1_MODE,
    PSM_ACT_C_P2_MODE,
    PSM_ACT_C_REMAP_KB,
    PSM_ACT_C_RESET_KB,
    PSM_ACT_C_REMAP_PAD,
    PSM_ACT_C_RESET_PAD
};

#define PSM_MAX_ROWS 24

typedef struct {
    const char *label;   /* row text (not owned; must outlive the frame) */
    const char *value;   /* right-aligned value, or NULL */
    int         action;  /* PSM_ACT_* */
    int         enabled; /* 0 => dim, not selectable (info row) */
} PsmRow;

/* Load the Modern-UI fonts from <asset_dir> (assets/menu). If they are
 * missing the module keeps its legacy bitmap renderer. */
void psx_shortcut_menu_init(const char *asset_dir);
/* Render at the window's drawable size (1:1 composite). Call each present. */
void psx_shortcut_menu_set_viewport(int w, int h);
void psx_shortcut_menu_set_open(int open);
int  psx_shortcut_menu_is_open(void);
int  psx_shortcut_menu_page(void);
void psx_shortcut_menu_set_page(int page);
void psx_shortcut_menu_move(int delta);
int  psx_shortcut_menu_selected(void);
int  psx_shortcut_menu_count(void);
int  psx_shortcut_menu_action_at(int index);
int  psx_shortcut_menu_action(void);

void psx_shortcut_menu_set_title(const char *title);
void psx_shortcut_menu_set_rows(const PsmRow *rows, int count);
/* Non-NULL while waiting for the next input to bind: draws a prompt. */
void psx_shortcut_menu_set_capturing(const char *prompt);
const char *psx_shortcut_menu_capturing(void);
void psx_shortcut_menu_set_hint(const char *hint);
/* Sidebar game badge (two short lines) and content-header tag. */
void psx_shortcut_menu_set_game_badge(const char *name, const char *sub);
void psx_shortcut_menu_set_page_tag(const char *tag);
/* Active sidebar category derived from the current page: 0 game, 1 video,
 * 2 controller. */
int  psx_shortcut_menu_category(void);
void psx_shortcut_menu_refresh(void);

int  psx_shortcut_menu_needs_present(void);
int  psx_shortcut_menu_overlay_image(const uint32_t **pixels, int *w, int *h);

#ifdef __cplusplus
}
#endif

#endif /* PSX_SHORTCUT_MENU_H */
