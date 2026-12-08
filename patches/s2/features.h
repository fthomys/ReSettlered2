/* What the patches of this directory offer each other. Every feature reads
 * its setting from settings.ini when it needs it; options.c calls the
 * apply functions when the player changes one on the ReSettlered II page. */
#ifndef S2R_FEATURES_H
#define S2R_FEATURES_H

#include "addr.h"
#include "mod.h"

/* speed.c */
int speed_get(void);
/* The speed patch or its starting speed changed on the Patches page */
void speed_patch_changed(void);
/* After the game handled key `key` with the speed at `before` */
void speed_after_key(int key, int before);

/* camera.c */
/* A key event of the game window `game`: true if the game must not see it */
bool camera_key(uint32_t game, int key);
/* Once per drawing of the game window's map view: map_per_ui is how many
 * map pixels span one UI screen pixel, inside says whether the pointer is
 * over it and not over an observation window */
void camera_frame(uint32_t window, double map_per_ui, bool inside);
/* The camera's position beyond whole map pixels, in map pixels */
void camera_fraction(uint32_t window, double *fx, double *fy);
/* a map window's flag for the game's right-drag scrolling, set by the
 * right button's press (event type 4 of FN_MAP_EVENT) */
#define MAP_RIGHT_DRAG 0x23

/* resolution.c */
/* Default for dynamic_res when unset in settings.ini (0 if a saved choice
 * already exists on upgrade, 1 on fresh setups). */
int resolution_dynamic_default(void);
/* Applies a new UI scale percentage or dynamic-resolution toggle from Settings */
void resolution_apply_ui_scale(int percent);
void resolution_apply_dynamic(bool on);
/* Called from present.c after FN_WINDOW_RUN on the main game window: returns
 * true when a live window resize triggered a screen/window rebuild. */
bool resolution_live_resize(uint32_t game_window, uint32_t esp, uint32_t ebp);
/* True while a live UI resize is about to rebuild the screen (so zoom.c skips
 * an intermediate map-only reallocation). */
bool resolution_resize_pending(void);

/* zoom.c */
/* Remembers the current map camera center before a live window resize rebuilds
 * the game window, so the rebuilt view restores the exact same spot. */
void zoom_save_camera(uint32_t game_window);
/* Restores the game's original terrain and output bitmaps on the game
 * window's map view before the window is destroyed (match exit or resize). */
void zoom_restore_view(uint32_t game_window);

/* seafaring.c */
/* Once per drawing of the game window's map view, before it is drawn */
void seafaring_frame(void);

/* unlock.c: before the menu page `page` is built */
void unlock_before_build(uint32_t page);

/* discord.c */
/* Once per drawing of the game window's map view */
void discord_frame(void);
/* The player switched the Discord status on or off */
void discord_apply(int on);

/* shuffle.c */
/* Once per pass of a window loop, in the menus and in a game */
void shuffle_frame(void);

/* options.c */
/* Applies setting changes made in the live in-game overlay and syncs language */
void options_poll_changes(void);

#endif
