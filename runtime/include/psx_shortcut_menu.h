#ifndef PSX_SHORTCUT_MENU_H
#define PSX_SHORTCUT_MENU_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* In-game shortcut menu (host-drawn, full-screen, composited like the
 * save-state browser). The menu module owns the layout + selection; the host
 * (main.cpp) performs the actions and supplies live status for the rows. */

enum {
    PSM_ACT_NONE = 0,
    /* actions page */
    PSM_ACT_QUICK_SAVE,
    PSM_ACT_QUICK_LOAD,
    PSM_ACT_SAVE_MENU,
    PSM_ACT_MEMCARDS,
    PSM_ACT_DISC,
    PSM_ACT_SCANLINES,
    PSM_ACT_FASTFWD,
    PSM_ACT_FULLSCREEN,
    PSM_ACT_SCREENSHOT,
    PSM_ACT_QUIT,
    /* memory-card page */
    PSM_ACT_MC_FORMAT1,
    PSM_ACT_MC_FORMAT2,
    PSM_ACT_MC_IMPORT1,
    PSM_ACT_MC_EXPORT1,
    PSM_ACT_MC_IMPORT2,
    PSM_ACT_MC_EXPORT2,
    PSM_ACT_MC_BACK
};

void psx_shortcut_menu_set_open(int open);
int  psx_shortcut_menu_is_open(void);
int  psx_shortcut_menu_page(void);
void psx_shortcut_menu_move(int delta);
int  psx_shortcut_menu_selected(void);
int  psx_shortcut_menu_count(void);
/* Action id for the row at `index` on the current page (or PSM_ACT_NONE). */
int  psx_shortcut_menu_action_at(int index);
/* Action id of the current selection. */
int  psx_shortcut_menu_action(void);
/* Switch to a page (0 = actions, 1 = memory cards); resets selection. */
void psx_shortcut_menu_set_page(int page);
/* Mark the panel dirty so it re-renders with fresh status. */
void psx_shortcut_menu_refresh(void);

/* Live status supplied by the host. */
void psx_shortcut_menu_set_status(int scanlines_on, int fastfwd_on,
                                  int fullscreen_on, int disc_count,
                                  int disc_mounted);
void psx_shortcut_menu_set_memcard_paths(const char *slot1, const char *slot2);

int  psx_shortcut_menu_needs_present(void);
int  psx_shortcut_menu_overlay_image(const uint32_t **pixels, int *w, int *h);

#ifdef __cplusplus
}
#endif

#endif /* PSX_SHORTCUT_MENU_H */
