/* The patches a player can switch, shared by the game's Patches page
 * (patches/s2/options.c) and the launcher (runtime/launcher.c).
 *
 * Each patch is a key in settings.ini. A patch that is off leaves the game
 * as it played in 1996; the patch code reads its key and falls through to
 * the original function. A sub-patch matters only while its parent is on.
 * Entries with values (count > 0) are no switch of their own but a value
 * of their parent, such as the camera's speed.
 *
 * Header only: the TinyCC build compiles the patches at start and sees
 * only what the runtime exports, and a table of constants needs no export. */
#ifndef S2R_PATCHLIST_H
#define S2R_PATCHLIST_H

#include <stdbool.h>

#include "rt.h"

typedef enum {
    PATCH_COMFORT,      /* how the game is handled; on by default, acts at once */
    PATCH_GAME,         /* what happens in the game; off by default, asks first */
    PATCH_FIX,          /* fixes of the game's faults; off by default, asks first */
    PATCH_CHEAT,        /* cheats; off by default, ask nothing */
} PatchGroup;

typedef enum {
    P_CAMERA_KEYS,
    P_CAMERA_SPEED,
    P_MIDDLE_DRAG,
    P_DRAG_BOARD,
    P_WHEEL_ZOOM,
    P_POINTER_STAYS,
    P_ACTIVITY_FOCUS,
    P_SMOOTH_SCROLL,
    P_SMOOTH_FIGURES,
    P_DISPLAY_PACE,
    P_MAX_FPS,
    P_SPEED,
    P_SPEED_START,
    P_MUSIC_SHUFFLE,
    P_SHUFFLE_ROUNDS,
    P_SEAFARING,
    P_HARBOUR_SITES,
    P_SHIP_FIXES,
    P_FIX_SHARE,
    P_FIX_WANT,
    P_FIX_ANCHOR,
    P_ALL_CHAPTERS,
    P_ALL_LANDS,
    P_COUNT
} PatchId;

#define PATCH_NO_PARENT -1

typedef struct {
    const char *key;
    PatchGroup group;
    int parent;
    int fallback;       /* the value when settings.ini has none */
    int count;          /* 0 for a switch (1 on, 0 off), else the number of values */
    int values[5];
    bool phone;         /* offered on a phone */
} PatchDef;

static const PatchDef patch_defs[P_COUNT] = {
    [P_CAMERA_KEYS] = {"camera_keys", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, false},
    [P_CAMERA_SPEED] = {"camera_speed", PATCH_COMFORT, P_CAMERA_KEYS, 2, 3, {1, 2, 3}, false},
    [P_MIDDLE_DRAG] = {"middle_drag", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, false},
    [P_DRAG_BOARD] = {"drag_board", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, true},
    [P_WHEEL_ZOOM] = {"wheel_zoom", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, true},
    [P_POINTER_STAYS] = {"pointer_stays", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, false},
    [P_ACTIVITY_FOCUS] = {"activity_focus", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, false},
    [P_SMOOTH_SCROLL] = {"smooth_scroll", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, true},
    [P_SMOOTH_FIGURES] = {"smooth_figures", PATCH_COMFORT, PATCH_NO_PARENT, 0, 0, {0}, true},
    [P_DISPLAY_PACE] = {"display_pace", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, true},
    [P_MAX_FPS] = {"max_fps", PATCH_COMFORT, P_DISPLAY_PACE, 0, 5, {0, 60, 120, 144, 240}, true},
    [P_SPEED] = {"speed_4x", PATCH_COMFORT, PATCH_NO_PARENT, 1, 0, {0}, true},
    [P_SPEED_START] = {"speed", PATCH_COMFORT, P_SPEED, 1, 3, {1, 2, 4}, true},
    [P_MUSIC_SHUFFLE] = {"music_shuffle", PATCH_COMFORT, PATCH_NO_PARENT, 0, 0, {0}, true},
    [P_SHUFFLE_ROUNDS] = {"music_shuffle_rounds", PATCH_COMFORT, P_MUSIC_SHUFFLE, 2, 3, {1, 2, 3}, true},
    [P_SEAFARING] = {"seafaring", PATCH_GAME, PATCH_NO_PARENT, 0, 0, {0}, true},
    [P_HARBOUR_SITES] = {"harbour_sites", PATCH_GAME, P_SEAFARING, 1, 0, {0}, true},
    [P_SHIP_FIXES] = {"ship_fixes", PATCH_FIX, PATCH_NO_PARENT, 0, 0, {0}, true},
    [P_FIX_SHARE] = {"fix_ship_share", PATCH_FIX, P_SHIP_FIXES, 1, 0, {0}, true},
    [P_FIX_WANT] = {"fix_harbour_want", PATCH_FIX, P_SHIP_FIXES, 1, 0, {0}, true},
    [P_FIX_ANCHOR] = {"fix_anchorage", PATCH_FIX, P_SHIP_FIXES, 1, 0, {0}, true},
    [P_ALL_CHAPTERS] = {"all_chapters", PATCH_CHEAT, PATCH_NO_PARENT, 0, 0, {0}, true},
    [P_ALL_LANDS] = {"all_lands", PATCH_CHEAT, PATCH_NO_PARENT, 0, 0, {0}, true},
};

/* Game patches and fixes change what happens in the game, saved games too:
 * switching one on asks first */
static inline bool patch_asks(PatchId id)
{
    return patch_defs[id].group == PATCH_GAME || patch_defs[id].group == PATCH_FIX;
}

static inline int patch_get(PatchId id)
{
    return settings_get(patch_defs[id].key, patch_defs[id].fallback);
}

/* A switch that is on, and its parent too */
static inline bool patch_on(PatchId id)
{
    int parent = patch_defs[id].parent;
    return patch_get(id) != 0 && (parent == PATCH_NO_PARENT || patch_on((PatchId)parent));
}

#ifdef __ANDROID__
#define PATCH_ON_THIS_DEVICE(id) (patch_defs[id].phone)
#else
#define PATCH_ON_THIS_DEVICE(id) true
#endif

#endif
