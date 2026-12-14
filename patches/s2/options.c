/* The ReSettlered II pages of the options menu.
 *
 * A green "ReSettlered II" button on the game's options page opens a page of
 * our own (PAGE_HUB) in the same style: Patches, Einstellungen, the key
 * overview and "Zurück".
 *
 * The Patches page lists what runtime/patchlist.h offers on this device,
 * grouped under headings. A switch is a small box, marked when the patch
 * is on, and its name; both are buttons with the same item. A sub-patch
 * stands indented under its parent, and while the parent is off its
 * buttons are grey and do nothing. A value (such as the camera's speed)
 * is one indented button whose label shows it; choosing it steps on.
 *
 * Einstellungen holds what is no patch: fullscreen, scaling, music, the
 * Discord status and the frame times (framestats.c). Every choice is stored in the runtime's settings.ini at
 * once and the page is built again so the labels follow. The texts come
 * from lang.h and are set each time a page is built, since the game's
 * language is only final once its command line has been read. */
#include <stdio.h>
#include <string.h>

#include "features.h"
#include "lang.h"
#include "menu.h"
#include "patchlist.h"

#define PAGE_HUB       PAGE_FIRST_OURS
#define PAGE_KEYS      (PAGE_FIRST_OURS + 1)
#define PAGE_PATCHES   (PAGE_FIRST_OURS + 2)
#define PAGE_PREFS     (PAGE_FIRST_OURS + 3)
#define PAGE_CONFIRM   (PAGE_FIRST_OURS + 4)   /* before a game patch goes on */

/* Item and text IDs from 0x3b00, unused by the game */
#define ITEM_OPEN      0x3b00
#define ITEM_BACK      0x3b01   /* to the game's options */
#define ITEM_KEYS      0x3b02
#define ITEM_UP        0x3b03   /* back to PAGE_HUB */
#define ITEM_PATCHES   0x3b05
#define ITEM_PREFS     0x3b06
#define ITEM_CONFIRM   0x3b07
#define ITEM_CANCEL    0x3b08
#define ITEM_ROWS_UP   0x3b09   /* the patch list's scroll buttons */
#define ITEM_ROWS_DOWN 0x3b0a
#define ITEM_INGAME    0x3b0f   /* button in the in-game Options window */
#define ITEM_END_GAME  0x2774   /* the game's End Game button in that window */
#define INGAME_WIN_W   244
#define INGAME_WIN_H   434
#define INGAME_GROW    28
#define ITEM_PREF      0x3b10   /* + setting index */
#define ITEM_PATCH     0x3b40   /* + PatchId */
#define TEXT_OPEN      0x3b00
#define TEXT_KEYS      0x3b02
#define TEXT_PATCHES   0x3b05
#define TEXT_PREFS     0x3b06
#define TEXT_CONFIRM   0x3b07
#define TEXT_CANCEL    0x3b08
#define TEXT_ROWS_UP   0x3b09
#define TEXT_ROWS_DOWN 0x3b0a
#define TEXT_PREF      0x3b10
#define TEXT_BOX       0x3b80   /* + PatchId, room for 32 */
#define TEXT_PATCH     0x3ba0   /* + PatchId, room for 32 */
#define TEXT_BACK      0x189    /* the game's "Zurück" */

#define LABEL_SIZE  64
#define HUB_Y       120
#define HUB_STEP    40
#define PREF_Y      74
#define PREF_STEP   34
#define PATCH_Y     50
#define PATCH_STEP  25
#define PATCH_X     110
#define PATCH_W     420
#define BOX_W       24
#define INDENT      30
#define BACK_Y      440
/* rows of the patch list on the page; more scroll with two buttons at the
 * right, as the game's own lists do */
#define VISIBLE_ROWS ((BACK_Y - 16 - PATCH_Y) / PATCH_STEP)
#define ROWS_X      (PATCH_X + PATCH_W + 8)
#define ROWS_W      (632 - ROWS_X)

/* ---- Einstellungen ---- */

typedef struct {
    LangText name;
    const char *key;            /* in settings.ini */
    int fallback;
    int count;
    int values[10];
    LangText shown[10];
    void (*apply)(int value);   /* NULL if the runtime reads the setting */
} Pref;

static void apply_fullscreen(int on)
{
    platform_set_fullscreen(on);
}

static void apply_dynamic_res(int on)
{
    resolution_apply_dynamic(on != 0);
}

static void apply_ui_scale(int scale)
{
    resolution_apply_ui_scale(scale);
}

static void apply_smooth(int on)
{
    platform_set_smooth(on);
}

enum {
    PREF_FULLSCREEN,
    PREF_DYNAMIC_RES,
    PREF_UI_SCALE,
    PREF_MAP_SCALE,
    PREF_SCALING,
    PREF_MUSIC,
    PREF_DISCORD,
    PREF_FPS,
    NPREFS
};

static Pref prefs[NPREFS] = {
    [PREF_FULLSCREEN] = {L_FULLSCREEN, "fullscreen", 0, 2, {0, 1}, {L_OFF, L_ON}, apply_fullscreen},
    [PREF_DYNAMIC_RES] = {L_DYNAMIC_RES, "dynamic_res", 1, 2, {1, 0}, {L_ON, L_OFF}, apply_dynamic_res},
    [PREF_UI_SCALE] = {L_UI_SCALE, "ui_scale", 0, 8,
                       {0, 100, 125, 150, 175, 200, 250, 300},
                       {L_SCALE_AUTO, L_SCALE_100, L_SCALE_125, L_SCALE_150,
                        L_SCALE_175, L_SCALE_200, L_SCALE_250, L_SCALE_300},
                       apply_ui_scale},
    [PREF_MAP_SCALE] = {L_MAP_SCALE, "map_scale", 0, 9,
                        {0, 75, 100, 125, 150, 175, 200, 250, 300},
                        {L_SCALE_MATCH_UI, L_SCALE_75, L_SCALE_100, L_SCALE_125,
                         L_SCALE_150, L_SCALE_175, L_SCALE_200, L_SCALE_250, L_SCALE_300},
                        NULL},
    [PREF_SCALING] = {L_SCALING, "smooth", 0, 2, {0, 1}, {L_SHARP, L_SMOOTH}, apply_smooth},
    /* "Siedler DS" (MUSIC_DS) only once the pieces are imported, see init */
    [PREF_MUSIC] = {L_MUSIC, "music", 0, 4, {0, 1, 2, 3, 4},
                    {L_MUSIC_AUTO, L_MUSIC_FM, L_MUSIC_GM, L_OFF, L_MUSIC_DS}, NULL},
    [PREF_DISCORD] = {L_DISCORD, "discord", 1, 2, {1, 0}, {L_ON, L_OFF}, discord_apply},
    /* framestats.c reads it once a second */
    [PREF_FPS] = {L_SHOW_FPS, "show_fps", 0, 2, {0, 1}, {L_OFF, L_ON}, NULL},
};

/* A phone is always on the whole screen and has no Discord client */
#ifdef __ANDROID__
static const int shown_prefs[] = {
    PREF_DYNAMIC_RES, PREF_UI_SCALE, PREF_MAP_SCALE,
    PREF_SCALING, PREF_MUSIC, PREF_FPS
};
#else
static const int shown_prefs[] = {
    PREF_FULLSCREEN, PREF_DYNAMIC_RES, PREF_UI_SCALE, PREF_MAP_SCALE,
    PREF_SCALING, PREF_MUSIC, PREF_DISCORD, PREF_FPS
};
#endif
#define NSHOWN_PREFS (int)(sizeof shown_prefs / sizeof shown_prefs[0])

static int pref_index(const Pref *p)
{
    int fallback = p == &prefs[PREF_DYNAMIC_RES] ? resolution_dynamic_default() : p->fallback;
    int v = settings_get(p->key, fallback);
    for (int i = 0; i < p->count; i++)
        if (p->values[i] == v)
            return i;
    return 0;
}

/* ---- Patches ---- */

static const struct {
    LangText name, touch;       /* touch: the name on a phone, 0 for the same */
    LangText shown[5];          /* for values */
} patch_texts[P_COUNT] = {
    [P_CAMERA_KEYS] = {L_CAMERA_KEYS, 0, {0}},
    [P_CAMERA_SPEED] = {L_CAMERA_SPEED, 0, {L_SLOW, L_NORMAL, L_FAST}},
    [P_MIDDLE_DRAG] = {L_MIDDLE_DRAG, 0, {0}},
    [P_DRAG_BOARD] = {L_DRAG_BOARD, L_DRAG_BOARD_TOUCH, {0}},
    [P_WHEEL_ZOOM] = {L_WHEEL_ZOOM, L_WHEEL_ZOOM_TOUCH, {0}},
    [P_POINTER_STAYS] = {L_POINTER_STAYS, 0, {0}},
    [P_ACTIVITY_FOCUS] = {L_ACTIVITY_FOCUS, 0, {0}},
    [P_SMOOTH_SCROLL] = {L_SMOOTH_SCROLL, 0, {0}},
    [P_SMOOTH_FIGURES] = {L_SMOOTH_FIGURES, 0, {0}},
    [P_DISPLAY_PACE] = {L_DISPLAY_PACE, 0, {0}},
    [P_MAX_FPS] = {L_MAX_FPS, 0, {L_FPS_DISPLAY, L_FPS_60, L_FPS_120, L_FPS_144, L_FPS_240}},
    [P_SPEED] = {L_SPEED, L_SPEED_TOUCH, {0}},
    [P_SPEED_START] = {L_SPEED_START, 0, {L_SPEED_1, L_SPEED_2, L_SPEED_4}},
    [P_MUSIC_SHUFFLE] = {L_MUSIC_SHUFFLE, 0, {0}},
    [P_SHUFFLE_ROUNDS] = {L_SHUFFLE_ROUNDS, 0, {L_ROUNDS_1, L_ROUNDS_2, L_ROUNDS_3}},
    [P_SEAFARING] = {L_SEAFARING, 0, {0}},
    [P_HARBOUR_SITES] = {L_HARBOUR_SITES, 0, {0}},
    [P_SHIP_FIXES] = {L_SHIP_FIXES, 0, {0}},
    [P_FIX_SHARE] = {L_FIX_SHARE, 0, {0}},
    [P_FIX_WANT] = {L_FIX_WANT, 0, {0}},
    [P_FIX_ANCHOR] = {L_FIX_ANCHOR, 0, {0}},
    [P_ALL_CHAPTERS] = {L_ALL_CHAPTERS, 0, {0}},
    [P_ALL_LANDS] = {L_ALL_LANDS, 0, {0}},
};

static const LangText group_names[] = {
    [PATCH_COMFORT] = L_GROUP_COMFORT,
    [PATCH_GAME] = L_GROUP_GAME,
    [PATCH_FIX] = L_GROUP_FIX,
    [PATCH_CHEAT] = L_GROUP_CHEAT,
};
#define NGROUPS (int)(sizeof group_names / sizeof group_names[0])

/* What the Patches page shows, top to bottom: a heading (group >= 0) or a
 * patch (id >= 0) */
typedef struct {
    int group, id;
} Row;

static Row rows[NGROUPS + P_COUNT];
static int nrows;

static void layout_patches(void)
{
    nrows = 0;
    for (int g = 0; g < NGROUPS; g++) {
        bool any = false;
        for (int id = 0; id < P_COUNT; id++)
            any |= patch_defs[id].group == (PatchGroup)g && PATCH_ON_THIS_DEVICE(id);
        if (!any)
            continue;
        rows[nrows++] = (Row){g, -1};
        for (int id = 0; id < P_COUNT; id++)
            if (patch_defs[id].group == (PatchGroup)g && PATCH_ON_THIS_DEVICE(id))
                rows[nrows++] = (Row){-1, id};
    }
}

static bool parent_on(int id)
{
    int parent = patch_defs[id].parent;
    return parent == PATCH_NO_PARENT || patch_on((PatchId)parent);
}

static int patch_index(int id)
{
    const PatchDef *d = &patch_defs[id];
    int v = patch_get((PatchId)id);
    for (int i = 0; i < d->count; i++)
        if (d->values[i] == v)
            return i;
    return 0;
}

/* Comfort patches act at once; the game patches are read when a game starts */
static void patch_changed(int id)
{
    if (id == P_SPEED || id == P_SPEED_START)
        speed_patch_changed();
}

/* ---- the widgets ---- */

static const LangText key_lines[] = {
    L_KEY_SPEED, L_KEY_ARROWS, L_KEY_BUILDING_STATUS, L_KEY_MIDDLE,
    L_KEY_RIGHT, L_KEY_WHEEL, L_KEY_FULLSCREEN, L_KEY_OPTIONS, L_KEY_SCREENSHOT,
};
#define NKEYLINES (int)(sizeof key_lines / sizeof key_lines[0])

#ifdef __ANDROID__
#define HUB_KEYS 0              /* no keyboard, no mouse */
#else
#define HUB_KEYS 1
#endif
#define NHUB (2 + HUB_KEYS + 1)

/* the confirmation before a game patch goes on */
static const LangText risk_lines[] = {L_RISK_1, L_RISK_2, L_RISK_3, L_RISK_4};
#define NRISK (int)(sizeof risk_lines / sizeof risk_lines[0])
static int confirming = -1;
static uint32_t risk_texts[NRISK], confirm_label, cancel_label, confirm_descs;
static uint32_t rows_up_label, rows_down_label;
static uint32_t title, page_title, open_label, keys_label, patches_label, prefs_label;
static uint32_t pref_labels[NPREFS], box_labels[P_COUNT], patch_labels[P_COUNT];
static uint32_t group_labels[NGROUPS], key_texts[NKEYLINES];
static uint32_t open_desc, hub_descs, up_desc, prefs_descs, patch_descs;
static uint32_t ingame_open_desc, ingame_btn_vtable;
static bool ingame_btn_vtable_ready;
static int last_lang = -1;

static void set_pref_label(int k)
{
    char s[LABEL_SIZE];
    snprintf(s, sizeof s, "%s: %s", lang(prefs[k].name), lang(prefs[k].shown[pref_index(&prefs[k])]));
    menu_set_string(pref_labels[k], LABEL_SIZE, s);
}

static void set_patch_labels(int id)
{
    const PatchDef *d = &patch_defs[id];
    char s[LABEL_SIZE];
    LangText name = patch_texts[id].name;
#ifdef __ANDROID__
    if (patch_texts[id].touch)
        name = patch_texts[id].touch;
#endif
    if (d->count)
        snprintf(s, sizeof s, "%s: %s", lang(name), lang(patch_texts[id].shown[patch_index(id)]));
    else
        snprintf(s, sizeof s, "%s", lang(name));
    menu_set_string(patch_labels[id], LABEL_SIZE, s);
    menu_set_string(box_labels[id], 4, !d->count && patch_get((PatchId)id) ? lang(L_CHECKED) : "");
}

/* The Patches page's buttons, made anew each time since a parent's switch
 * turns its sub-patches grey; returns how many */
static int first_row;           /* the list's top row on the page */

static bool row_shown(int r)
{
    return r >= first_row && r < first_row + VISIBLE_ROWS;
}

static int row_y(int r)
{
    return PATCH_Y + PATCH_STEP * (r - first_row);
}

static int patch_buttons(void)
{
    int n = 0;
    if (first_row > nrows - VISIBLE_ROWS)
        first_row = nrows - VISIBLE_ROWS;
    if (first_row < 0)
        first_row = 0;
    for (int r = 0; r < nrows; r++) {
        int id = rows[r].id;
        if (id < 0 || !row_shown(r))
            continue;
        const PatchDef *d = &patch_defs[id];
        int y = row_y(r);
        int x = PATCH_X + (d->parent == PATCH_NO_PARENT ? 0 : INDENT);
        int style = parent_on(id) ? STYLE_GREEN : STYLE_GREY;
        /* a value lines up with the names of the sub-patches */
        if (d->count)
            x = PATCH_X + INDENT + BOX_W + 6;
        set_patch_labels(id);
        if (!d->count) {
            menu_button_desc(patch_descs + BUTTON_DESC_SIZE * n++, x, y, BOX_W, 20,
                             TEXT_BOX + id, style, ITEM_PATCH + id);
            x += BOX_W + 6;
        }
        menu_button_desc(patch_descs + BUTTON_DESC_SIZE * n++, x, y, PATCH_X + PATCH_W - x, 20,
                         TEXT_PATCH + id, style, ITEM_PATCH + id);
    }
    if (nrows > VISIBLE_ROWS) {
        menu_set_string(rows_up_label, LABEL_SIZE, lang(L_ROWS_UP));
        menu_set_string(rows_down_label, LABEL_SIZE, lang(L_ROWS_DOWN));
        menu_button_desc(patch_descs + BUTTON_DESC_SIZE * n++, ROWS_X, PATCH_Y, ROWS_W, 20, TEXT_ROWS_UP,
                         first_row > 0 ? STYLE_GREEN : STYLE_GREY, ITEM_ROWS_UP);
        menu_button_desc(patch_descs + BUTTON_DESC_SIZE * n++, ROWS_X, row_y(first_row + VISIBLE_ROWS - 1), ROWS_W, 20,
                         TEXT_ROWS_DOWN, first_row + VISIBLE_ROWS < nrows ? STYLE_GREEN : STYLE_GREY,
                         ITEM_ROWS_DOWN);
    }
    menu_button_desc(patch_descs + BUTTON_DESC_SIZE * n++, 220, BACK_Y, 200, 20,
                     TEXT_BACK, STYLE_RED, ITEM_UP);
    return n;
}

static void built(uint32_t page, int number)
{
    switch (number) {
    case PAGE_OPTIONS:
        menu_add_buttons(page, open_desc, 1);
        break;
    case PAGE_HUB:
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, title);
        menu_set_string(patches_label, LABEL_SIZE, lang(L_PATCHES));
        menu_set_string(prefs_label, LABEL_SIZE, lang(L_SETTINGS));
        menu_set_string(keys_label, LABEL_SIZE, lang(L_KEYS));
        menu_add_buttons(page, hub_descs, NHUB);
        break;
    case PAGE_PATCHES:
        menu_set_string(page_title, LABEL_SIZE, lang(L_PATCHES));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, page_title);
        {
            int count = patch_buttons();      /* first, it settles first_row */
            for (int r = 0; r < nrows; r++) {
                int g = rows[r].group;
                if (g < 0 || !row_shown(r))
                    continue;
                menu_set_string(group_labels[g], LABEL_SIZE, lang(group_names[g]));
                menu_add_text(page, PATCH_X, row_y(r), PATCH_W, 20, STYLE_TEXT, group_labels[g]);
            }
            menu_add_buttons(page, patch_descs, count);
        }
        break;
    case PAGE_PREFS:
        menu_set_string(page_title, LABEL_SIZE, lang(L_SETTINGS));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, page_title);
        for (int i = 0; i < NSHOWN_PREFS; i++)
            set_pref_label(shown_prefs[i]);
        menu_add_buttons(page, prefs_descs, NSHOWN_PREFS + 1);
        break;
    case PAGE_CONFIRM:
        menu_set_string(page_title, LABEL_SIZE, lang(L_RISK_TITLE));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, page_title);
        for (int i = 0; i < NRISK; i++) {
            menu_set_string(risk_texts[i], LABEL_SIZE, lang(risk_lines[i]));
            menu_add_text(page, 20, 120 + 30 * i, 600, 20, STYLE_TEXT, risk_texts[i]);
        }
        menu_set_string(confirm_label, LABEL_SIZE, lang(L_RISK_CONFIRM));
        menu_set_string(cancel_label, LABEL_SIZE, lang(L_RISK_CANCEL));
        menu_add_buttons(page, confirm_descs, 2);
        break;
    case PAGE_KEYS:
        menu_set_string(page_title, LABEL_SIZE, lang(L_KEYS));
        menu_add_text(page, 70, 20, 500, 20, STYLE_TITLE, page_title);
        for (int i = 0; i < NKEYLINES; i++) {
            LangText line = key_lines[i];
            if (line == L_KEY_SCREENSHOT && user_portable())
                line = L_KEY_SCREENSHOT_PORTABLE;
            menu_set_string(key_texts[i], LABEL_SIZE, lang(line));
            menu_add_text(page, 20, 90 + 30 * i, 600, 20, STYLE_TEXT, key_texts[i]);
        }
        menu_add_buttons(page, up_desc, 1);
        break;
    }
}

static bool event(uint32_t page, uint16_t *item)
{
    switch (*item) {
    case ITEM_OPEN:
    case ITEM_UP:
        menu_show(page, PAGE_HUB);
        return true;
    case ITEM_BACK:
        menu_show(page, PAGE_OPTIONS);
        return true;
    case ITEM_KEYS:
        menu_show(page, PAGE_KEYS);
        return true;
    case ITEM_PATCHES:
        menu_show(page, PAGE_PATCHES);
        return true;
    case ITEM_PREFS:
        menu_show(page, PAGE_PREFS);
        return true;
    case ITEM_ROWS_UP:
    case ITEM_ROWS_DOWN:
        first_row += (*item == ITEM_ROWS_UP ? -1 : 1) * VISIBLE_ROWS / 2;
        menu_show(page, PAGE_PATCHES);
        return true;
    }
    int id = *item - ITEM_PATCH;
    if (id >= 0 && id < P_COUNT) {
        const PatchDef *d = &patch_defs[id];
        if (parent_on(id)) {
            int v = d->count ? d->values[(patch_index(id) + 1) % d->count] : !patch_get((PatchId)id);
            /* a game patch acts at once, in the running game too: ask first */
            if (patch_asks((PatchId)id) && !d->count && v) {
                confirming = id;
                menu_show(page, PAGE_CONFIRM);
                return true;
            }
            settings_set(d->key, v);
            patch_changed(id);
        }
        menu_show(page, PAGE_PATCHES);
        return true;
    }
    if (*item == ITEM_CONFIRM || *item == ITEM_CANCEL) {
        if (*item == ITEM_CONFIRM && confirming >= 0) {
            settings_set(patch_defs[confirming].key, 1);
            patch_changed(confirming);
        }
        confirming = -1;
        menu_show(page, PAGE_PATCHES);
        return true;
    }
    int k = *item - ITEM_PREF;
    if (k < 0 || k >= NPREFS)
        return false;
    const Pref *p = &prefs[k];
    int v = p->values[(pref_index(p) + 1) % p->count];
    settings_set(p->key, v);
    if (p->apply)
        p->apply(v);
    menu_show(page, PAGE_PREFS);
    return true;
}

static uint32_t text(uint32_t id, uint32_t ret)
{
    (void)ret;
    if (id == TEXT_OPEN)
        return open_label;
    if (id == TEXT_KEYS)
        return keys_label;
    if (id == TEXT_PATCHES)
        return patches_label;
    if (id == TEXT_PREFS)
        return prefs_label;
    if (id == TEXT_CONFIRM)
        return confirm_label;
    if (id == TEXT_CANCEL)
        return cancel_label;
    if (id == TEXT_ROWS_UP)
        return rows_up_label;
    if (id == TEXT_ROWS_DOWN)
        return rows_down_label;
    if (id >= TEXT_PREF && id < TEXT_PREF + NPREFS)
        return pref_labels[id - TEXT_PREF];
    if (id >= TEXT_BOX && id < TEXT_BOX + P_COUNT)
        return box_labels[id - TEXT_BOX];
    if (id >= TEXT_PATCH && id < TEXT_PATCH + P_COUNT)
        return patch_labels[id - TEXT_PATCH];
    return 0;
}

static void on_ingame_open(void)
{
    platform_set_language(RW(LANGUAGE) == 1);
    platform_open_options();
    MOD_RETURN(0);
}

void options_poll_changes(void)
{
    int german = RW(LANGUAGE) == 1;
    if (german != last_lang) {
        last_lang = german;
        platform_set_language(german);
    }
    uint32_t bits = platform_take_changes();
    if (!bits)
        return;
    if (bits & PLATFORM_CHANGE_DYNAMIC_RES)
        resolution_apply_dynamic(settings_get("dynamic_res", 1) != 0);
    if (bits & PLATFORM_CHANGE_UI_SCALE)
        resolution_apply_ui_scale(settings_get("ui_scale", 0));
    if (bits & PLATFORM_CHANGE_SPEED)
        speed_patch_changed();
    if (bits & PLATFORM_CHANGE_DISCORD)
        discord_apply(settings_get("discord", 1));
}

/* Adds a green "ReSettlered II" button inside Settlers II's in-game Options
 * window (244x434) right above the red End Game button (item 0x2774). */
MOD_REPLACE(FN_WINDOW_ADD)
{
    uint32_t win = EAX, widget = EDX;
    bool is_end_btn = win && widget &&
                      RW(win + 8) == INGAME_WIN_W && RW(win + 10) == INGAME_WIN_H &&
                      RW(widget + 0x13) == ITEM_END_GAME;
    if (!is_end_btn) {
        MOD_ORIGINAL(FN_WINDOW_ADD);
        return;
    }
    /* Move End Game down to make room for our button */
    WW(widget + 6, (uint16_t)(RW(widget + 6) + INGAME_GROW));
    MOD_ORIGINAL(FN_WINDOW_ADD);

    CPU saved = cpu;
    int16_t wy = (int16_t)RW(win + 6);
    if (wy >= INGAME_GROW / 2)
        WW(win + 6, (uint16_t)(wy - INGAME_GROW / 2));
    /* Resize through the window's virtual resize method (vtable +0x2c) so
     * its stone frame, corners and minimize/restore state stay in sync. */
    uint32_t resize_fn = RD(RD(win) + 0x2cu);
    EAX = win;
    EDX = INGAME_WIN_W;
    EBX = INGAME_WIN_H + INGAME_GROW;
    PUSH32(MOD_CALL_RET);
    SHADOW_PUSH(MOD_CALL_RET);
    rt_call(resize_fn);
    rt_shadow_top--;
    if (cpu.last_ret != MOD_CALL_RET)
        fatal("options window resize did not return normally");

    /* Add a native green "ReSettlered II" button with a cloned vtable whose
     * click handler (+0x58) opens the live overlay. */
    EAX = 0x23;
    MOD_CALL(FN_WIDGET_ALLOC);
    if (EAX) {
        EDX = ingame_open_desc;
        MOD_CALL(FN_BUTTON_NEW);
        uint32_t btn = EAX;
        if (!ingame_btn_vtable_ready) {
            memcpy(MEM + ingame_btn_vtable, MEM + RD(btn), 0x60);
            WD(ingame_btn_vtable + 0x58, rt_register_cb(on_ingame_open));
            ingame_btn_vtable_ready = true;
        }
        WD(btn, ingame_btn_vtable);
        EAX = win;
        EDX = btn;
        MOD_CALL(FN_WINDOW_ADD);
    }
    cpu = saved;
}

static MenuHook hook = {.built = built, .event = event, .text = text};

static void init(void)
{
    if (dsmusic_imported()) {
        Pref *m = &prefs[PREF_MUSIC];
        m->values[3] = MUSIC_DS;
        m->shown[3] = L_MUSIC_DS;
        m->values[4] = MUSIC_OFF;
        m->shown[4] = L_OFF;
        m->count = 5;
    }
    layout_patches();
    title = menu_string("ReSettlered II", 16);
    open_label = menu_string("ReSettlered II", 16);
    page_title = menu_string("", LABEL_SIZE);
    keys_label = menu_string("", LABEL_SIZE);
    patches_label = menu_string("", LABEL_SIZE);
    prefs_label = menu_string("", LABEL_SIZE);
    for (int k = 0; k < NPREFS; k++)
        pref_labels[k] = menu_string("", LABEL_SIZE);
    for (int id = 0; id < P_COUNT; id++) {
        box_labels[id] = menu_string("", 4);
        patch_labels[id] = menu_string("", LABEL_SIZE);
    }
    for (int g = 0; g < NGROUPS; g++)
        group_labels[g] = menu_string("", LABEL_SIZE);
    for (int i = 0; i < NKEYLINES; i++)
        key_texts[i] = menu_string("", LABEL_SIZE);

    /* on the options page, between the mouse lines and "Zurück" */
    open_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(open_desc, 170, 370, 300, 20, TEXT_OPEN, STYLE_GREEN, ITEM_OPEN);
    /* in the in-game Options window, right above the red End Game button */
    ingame_open_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(ingame_open_desc, 39, 385, 168, 24, TEXT_OPEN, STYLE_GREEN, ITEM_INGAME);
    ingame_btn_vtable = mod_alloc(0x60);

    hub_descs = mod_alloc(BUTTON_DESC_SIZE * NHUB);
    menu_button_desc(hub_descs, 170, HUB_Y, 300, 20, TEXT_PATCHES, STYLE_GREEN, ITEM_PATCHES);
    menu_button_desc(hub_descs + BUTTON_DESC_SIZE, 170, HUB_Y + HUB_STEP, 300, 20,
                     TEXT_PREFS, STYLE_GREEN, ITEM_PREFS);
    if (HUB_KEYS)
        menu_button_desc(hub_descs + BUTTON_DESC_SIZE * 2, 170, HUB_Y + 2 * HUB_STEP, 300, 20,
                         TEXT_KEYS, STYLE_GREEN, ITEM_KEYS);
    menu_button_desc(hub_descs + BUTTON_DESC_SIZE * (NHUB - 1), 220, BACK_Y, 200, 20,
                     TEXT_BACK, STYLE_RED, ITEM_BACK);

    for (int i = 0; i < NRISK; i++)
        risk_texts[i] = menu_string("", LABEL_SIZE);
    confirm_label = menu_string("", LABEL_SIZE);
    rows_up_label = menu_string("", LABEL_SIZE);
    rows_down_label = menu_string("", LABEL_SIZE);
    cancel_label = menu_string("", LABEL_SIZE);
    confirm_descs = mod_alloc(BUTTON_DESC_SIZE * 2);
    menu_button_desc(confirm_descs, 100, 300, 200, 20, TEXT_CANCEL, STYLE_RED, ITEM_CANCEL);
    menu_button_desc(confirm_descs + BUTTON_DESC_SIZE, 340, 300, 200, 20, TEXT_CONFIRM, STYLE_GREEN, ITEM_CONFIRM);

    up_desc = mod_alloc(BUTTON_DESC_SIZE);
    menu_button_desc(up_desc, 220, BACK_Y, 200, 20, TEXT_BACK, STYLE_RED, ITEM_UP);

    prefs_descs = mod_alloc(BUTTON_DESC_SIZE * (NSHOWN_PREFS + 1));
    for (int i = 0; i < NSHOWN_PREFS; i++)
        menu_button_desc(prefs_descs + BUTTON_DESC_SIZE * i, 120, PREF_Y + PREF_STEP * i, 400, 20,
                         TEXT_PREF + shown_prefs[i], STYLE_GREEN, ITEM_PREF + shown_prefs[i]);
    menu_button_desc(prefs_descs + BUTTON_DESC_SIZE * NSHOWN_PREFS, 220, BACK_Y, 200, 20,
                     TEXT_BACK, STYLE_RED, ITEM_UP);

    /* two buttons per switch, one per value, and "Zurück" */
    patch_descs = mod_alloc(BUTTON_DESC_SIZE * (2 * P_COUNT + 3));
    menu_hook(&hook);
}

MOD("options", init);
