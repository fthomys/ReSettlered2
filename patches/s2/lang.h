/* The texts the patches show, in the game's language.
 *
 * Each language has one file, lang_<code>.c, with a table indexed by the
 * IDs below; the texts are UTF-8 and menu_set_string turns them into the
 * game's code page. The language of runtime/language.c decides: the
 * player's or the system's, else the game's own, which the word LANGUAGE
 * holds (1 for German, 0 for English, set by the build and by the command
 * line options DT and ENG). A text missing from a table, or a language
 * without a table, falls back to English, so lang_en.c has every text,
 * including the ones every language writes the same way. */
#ifndef S2R_LANG_H
#define S2R_LANG_H

typedef enum {
    /* the ReSettlered II pages */
    L_PATCHES,
    L_SETTINGS,
    L_KEYS,                 /* button and title of the key overview */
    L_ON,
    L_OFF,
    /* the settings */
    L_FULLSCREEN,
    L_DYNAMIC_RES,
    L_UI_SCALE,
    L_MAP_SCALE,
    L_SCALE_AUTO,
    L_SCALE_MATCH_UI,
    L_SCALE_75,
    L_SCALE_100,
    L_SCALE_125,
    L_SCALE_150,
    L_SCALE_175,
    L_SCALE_200,
    L_SCALE_250,
    L_SCALE_300,
    L_SCALING,
    L_SHARP,
    L_SMOOTH,
    L_MUSIC,
    L_MUSIC_AUTO,
    L_MUSIC_FM,
    L_MUSIC_GM,
    L_MUSIC_DS,
    L_DISCORD,
    L_DISPLAY_PACE,
    L_MAX_FPS,
    L_FPS_DISPLAY,
    L_FPS_60,
    L_FPS_120,
    L_FPS_144,
    L_FPS_240,
    L_SHOW_FPS,
    /* the confirmation before a game patch goes on, four lines */
    L_RISK_TITLE,
    L_RISK_1,
    L_RISK_2,
    L_RISK_3,
    L_RISK_4,
    L_RISK_CONFIRM,
    L_RISK_CANCEL,
    /* the patches (runtime/patchlist.h): the groups, then the patches and
     * their values; _TOUCH is the name on a phone */
    L_GROUP_COMFORT,
    L_GROUP_GAME,
    L_CHECKED,              /* in the box of a patch that is on */
    L_CAMERA_KEYS,
    L_CAMERA_SPEED,
    L_SLOW,
    L_NORMAL,
    L_FAST,
    L_MIDDLE_DRAG,
    L_DRAG_BOARD,
    L_DRAG_BOARD_TOUCH,
    L_WHEEL_ZOOM,
    L_WHEEL_ZOOM_TOUCH,
    L_POINTER_STAYS,
    L_ACTIVITY_FOCUS,
    L_SMOOTH_SCROLL,
    L_SMOOTH_FIGURES,
    L_SPEED,
    L_SPEED_TOUCH,
    L_SPEED_START,
    L_SPEED_1,
    L_SPEED_2,
    L_SPEED_4,
    L_MUSIC_SHUFFLE,
    L_SHUFFLE_ROUNDS,
    L_ROUNDS_1,
    L_ROUNDS_2,
    L_ROUNDS_3,
    L_SEAFARING,
    L_HARBOUR_SITES,
    L_GROUP_FIX,
    L_ROWS_UP,              /* the patch list's scroll buttons */
    L_ROWS_DOWN,
    L_SHIP_FIXES,
    L_FIX_SHARE,
    L_FIX_WANT,
    L_FIX_ANCHOR,
    L_GROUP_CHEAT,
    L_ALL_CHAPTERS,
    L_ALL_LANDS,
    /* the key overview, one line each */
    L_KEY_SPEED,
    L_KEY_ARROWS,
    L_KEY_BUILDING_STATUS,
    L_KEY_MIDDLE,
    L_KEY_RIGHT,
    L_KEY_WHEEL,
    L_KEY_FULLSCREEN,
    L_KEY_OPTIONS,
    L_KEY_SCREENSHOT,
    L_KEY_SCREENSHOT_PORTABLE,
    /* the resolution menu: the word after "1920*1080", as the game's own
     * buttons write it */
    L_PIXELS,
    /* the map chooser: the section with the maps of "Die Siedler DS" */
    L_DS_MAPS,
    /* Discord's line under the player's name, seen by their friends */
    L_DISCORD_MENU,
    /* Discord's line when the pointer rests on the logo */
    L_DISCORD_LOGO,
    L_DISCORD_FREE,
    L_DISCORD_ROMAN,
    L_DISCORD_CAMPAIGN,
    L_COUNT
} LangText;

extern const char *const lang_de[L_COUNT];
extern const char *const lang_en[L_COUNT];
extern const char *const lang_it[L_COUNT];

/* The text in the game's current language, UTF-8 */
const char *lang(LangText id);

#endif
