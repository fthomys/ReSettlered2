/* The launcher window of the launcher build (docs/launcher.md) and what it
 * asks of the rest of that build. Only the program's own C files include
 * this; the game code TinyCC compiles never sees it, so it may use SDL. */
#ifndef S2R_LAUNCHER_H
#define S2R_LAUNCHER_H

#include <stdbool.h>
#include <stddef.h>

#include <SDL3/SDL.h>

/* How far a long task has come: the worker thread writes, the window
 * reads. total stays 0 while the size is not known. */
typedef struct Progress {
    SDL_AtomicInt done, total;  /* KiB when copying */
} Progress;

/* install.c: whether there is a copy of a supported game, and the name of
 * its config (s2_v151.json and the like) */
bool module_installed(char *config, size_t configsz);
/* the copy itself, game/ in user_app_dir() */
const char *module_installed_dir(void);
/* whether the game's folder dir holds the files every edition needs to
 * play; if not, missing names the first of them */
bool module_complete(const char *dir, char *missing, size_t missingsz);
#ifdef __ANDROID__
/* deletes the folder the picker copied for module_install */
void module_import_remove(const char *dir);
#endif

#ifdef __ANDROID__
/* android.c, the data folder in shared storage (docs/android.md, Data
 * folder): whether the app may write there, Android's page that allows it,
 * its folder picker, and what the launcher offers when nothing was chosen */
bool android_data_access(void);
void android_ask_access(void);
void android_pick_data(void);
void android_default_data_folder(char *out, size_t n);
/* remembers dir for the next starts */
bool android_keep_data_folder(const char *dir);
/* whether dir holds data that moves along (anything but the app's own) */
bool android_holds_data(const char *dir);
/* whether dir may become the data folder: empty, or one used before */
bool android_folder_free(const char *dir);
/* moves the data from one folder into the other, counting the files in
 * progress; false with the reason in err */
bool android_move_data(const char *from, const char *to, Progress *progress, char *err, size_t errsz);
/* launcher.c: the answers of the picker and the access page, on Java's
 * thread; path and error NULL when the player cancelled */
void android_data_picked(const char *path, const char *error);
void android_access_done(bool granted);
#endif

/* module_tcc.c: the translation of game_dir's S2.EXE into gen_dir.
 * module_translated tells whether gen_dir is up to date; module_translate
 * makes it so, in a process of its own, and returns false with the last
 * message of that process in err when it fails. */
bool module_translated(const char *game_dir, const char *gen_dir);
bool module_translate(const char *game_dir, const char *gen_dir, char *err, size_t errsz);
/* The game module gcc builds from gen_dir after a translation, with the gcc
 * beside the program (Windows and Linux; docs/launcher.md, "The GCC
 * module"). module_gcc_wanted tells whether there is a gcc and gen_dir has
 * no module yet, nor a failed attempt; module_build_gcc counts the files
 * in progress (or NULL) and returns false with the reason in err, and the
 * game then runs on TinyCC's code. */
bool module_gcc_wanted(const char *gen_dir);
bool module_build_gcc(const char *gen_dir, Progress *progress, char *err, size_t errsz);

/* lbm.c: a picture of the game (GFX/PICS/SETUP010.LBM and the others) as w * h ARGB pixels,
 * malloc'd; NULL when the file is missing or not such a picture */
uint32_t *lbm_load(const char *path, int *w, int *h);

/* launcher_<code>.c: the window's texts, UTF-8, one table per language of
 * rt.h; a text a table lacks is shown in English */
typedef enum {
    T_SUBTITLE,
    T_QUIT,
    T_BACK,
    T_OK,
    T_ERROR,
    T_WELCOME_TITLE,
    T_WELCOME_TEXT,
    T_WELCOME_COPY,
    T_WELCOME_COPY_APP,     /* the same on Android, where the copy stays in the app */
    T_COMFORT_PATCHES,
    T_COMFORT_HINT,
    T_COMFORT_HINT_TOUCH,   /* the same on a phone */
    T_GAME_PATCHES,
    T_GAME_HINT,
    T_CHOOSE_FOLDER,
    T_COPY_TITLE,
    T_COPY_FROM,            /* %s: the folder */
    T_COPY_AMOUNT,          /* %d of %d MB */
    T_DS_TITLE,
    T_DS_TEXT,
    T_DS_CHOOSE,
    T_SKIP,
    T_TRANSLATE_TITLE,
    T_TRANSLATE_TEXT,
    T_GCC_TITLE,
    T_GCC_TEXT,
    T_GCC_FAILED,
    T_PLAY,
    T_MAPS,
    T_SETTINGS,
    T_TOOLS,
    T_EDITION_DE,
    T_EDITION_EN,
    T_EDITION_GOG,
    T_GAME_COPIED,
    T_MAPS_TEXT,
    T_MAPS_COUNT,           /* own maps, DS maps */
    T_DS_IMPORT,
    T_MAP_IMPORT,
    T_MAPS_OPEN,
    T_DS_DONE,              /* %d maps */
    T_MAP_DONE,             /* %s: the DOS name */
    T_SETTINGS_TEXT,
    T_SET_FULLSCREEN,
    T_SET_SCALING,
    T_SET_MUSIC,
    T_SET_SOUNDFONT,        /* %s: its name or T_SOUNDFONT_NONE */
    T_SOUNDFONT_NONE,
    T_SOUNDFONT_HINT,       /* below the settings while there is none */
    T_SOUNDFONT_DONE,       /* %s: its name */
    T_NOT_SOUNDFONT,
    /* the SoundFont window: GeneralUser GS from the net or a file */
    T_SF_TITLE,             /* no "MIDI": the blackletter I reads as J */
    T_SF_TEXT,
    T_SF_DOWNLOAD,
    T_SF_CHOOSE,
    T_SF_LICENSE,
    T_SF_LOADING,           /* %d of %d MB */
    T_DOWNLOAD_FAILED,
    T_CANCEL,
    T_SET_LANGUAGE,         /* %s: the language's own name */
    T_SET_PATCHES,
    T_SET_FPS,              /* %s: on or off */
    /* before a game patch goes on */
    T_RISK_TITLE,
    T_RISK_TEXT,
    T_RISK_CONFIRM,
    T_RISK_CANCEL,
    T_SET_LOG,
    T_ON,
    T_OFF,
    T_SHARP,
    T_SMOOTH,
    T_MUSIC_AUTO,
    T_MUSIC_FM,
    T_MUSIC_GM,
    T_MUSIC_DS,
    /* the Patches page, runtime/patchlist.h; _TOUCH is the name on a phone */
    T_PATCHES_TEXT,
    T_GROUP_COMFORT,
    T_GROUP_GAME,
    T_GROUP_FIX,
    T_GROUP_CHEAT,
    T_P_CAMERA_KEYS,
    T_P_CAMERA_SPEED,       /* %s: slow, normal or fast */
    T_SLOW,
    T_NORMAL,
    T_FAST,
    T_P_MIDDLE_DRAG,
    T_P_DRAG_BOARD,
    T_P_DRAG_BOARD_TOUCH,
    T_P_WHEEL_ZOOM,
    T_P_WHEEL_ZOOM_TOUCH,
    T_P_POINTER_STAYS,
    T_P_ACTIVITY_FOCUS,
    T_P_SMOOTH_SCROLL,
    T_P_SMOOTH_FIGURES,
    T_P_DISPLAY_PACE,
    T_P_MAX_FPS,            /* %s: the display's or a number */
    T_FPS_DISPLAY,
    T_P_SPEED,
    T_P_SPEED_TOUCH,
    T_P_SPEED_START,        /* %d: 1, 2 or 4 */
    T_P_MUSIC_SHUFFLE,
    T_P_SHUFFLE_ROUNDS,     /* %d: 1 to 3 */
    T_P_SEAFARING,
    T_P_HARBOUR_SITES,
    T_P_SHIP_FIXES,
    T_P_FIX_SHARE,
    T_P_FIX_WANT,
    T_P_FIX_ANCHOR,
    T_P_ALL_CHAPTERS,
    T_P_ALL_LANDS,
    T_LOG_NORMAL,
    T_LOG_DEBUG,
    T_LOG_TRACE,
    T_TOOLS_TEXT,
    T_CHANGE_FOLDER,
    T_RETRANSLATE,
    T_CHECK,
    T_OPEN_SAVES,
    T_OPEN_DATA,
    T_OPEN_LOG,
    T_CHECK_OK,             /* %s: the edition */
    T_CHECK_BAD,
    T_TRANSLATED,
    T_NOT_DS,
    T_NOT_MAP,
    T_NOT_SAVED,
    T_NO_EXE,
    T_UNKNOWN_EXE,
    T_INCOMPLETE,
    T_COPY_FAILED,
    T_TRANSLATE_FAILED,
    T_GAME_FAILED,
    T_GAME_CRASHED,         /* %d: exit code */
    T_GAME_NOT_STARTED,
    T_SEE_LOG,
    T_UPDATE_AVAILABLE,     /* %s: the version */
    T_UPDATE_BUTTON,
    T_UPDATE_TITLE,
    T_UPDATE_TEXT,          /* %s: the version */
    T_UPDATE_FAILED,
    T_SET_UPDATES,          /* %s: the channel */
    T_UPD_STABLE,
    T_UPD_NIGHTLY,
    T_CHECK_UPDATES,
    T_UPDATE_NONE,
    T_UPDATE_CHECK_FAILED,
    T_UPDATE_SELF_BUILT,
    T_UPDATE_BROWSER,       /* Android: the APK is downloading in the browser */
    T_PREPARED,             /* RecompLauncher's setup is done (recomplauncher.c) */
    T_LANGUAGE_TITLE,
    T_HUD_SPEED,
    T_HUD_PAUSE,
    /* Android: instead of everything on a tablet held upright */
    T_TURN_TITLE,           /* blackletter: no capital I */
    T_TURN_TEXT,
    /* this build is older than the one that ran last (an older release
     * installed over a newer one, or a nightly left for a release) */
    T_DOWNGRADE_TITLE,
    T_DOWNGRADE_TEXT,       /* %s: the date of the build that ran last, %s: this one's */
    /* the main page's link to the other projects, and the window it opens */
    T_PROJECTS_BUTTON,
    T_PROJECTS_TITLE,       /* blackletter: no capital I */
    T_PROJECT_S4,           /* what ReSettlered IV is */
    T_PROJECT_OPEN,
    T_DISCORD,              /* the main page's button to the project's Discord server */
    /* Android's data folder (docs/android.md, Data folder) */
    T_DATA_TITLE,
    T_DATA_TEXT,
    T_DATA_MOVE,            /* after T_DATA_TEXT when there is data to move */
    T_DATA_AT,              /* %s: the folder */
    T_DATA_LOST,            /* %s: the folder */
    T_DATA_USE,
    T_DATA_PICK,
    T_DATA_APP,
    T_DATA_APP_WARN,
    T_DATA_APP_USE,
    T_DATA_IN_APP,
    T_DATA_CHANGE,
    T_DATA_MOVING,
    T_DATA_ACCESS,
    T_DATA_OCCUPIED,
    T_DATA_REMOTE,
    T_DATA_FAILED,
    T_COUNT
} Text;

extern const char *const launcher_de[T_COUNT], *const launcher_en[T_COUNT],
    *const launcher_it[T_COUNT];
const char *tr(Text t);
/* launcher.c: what to tell the player for a LAUNCH_ reason (rt.h) */
Text launcher_reason(int r);

/* A file's own name, the last part of its path. Android's file picker
 * answers with a content:// URI whose last part holds it escaped
 * (Download%2FX.SWD). Empty when there is none. (launcher.c) */
void file_name(const char *path, char *name, size_t namesz);

/* GeneralUser GS by S. Christian Collins, which the launcher offers to
 * download. Its license (v2.0) lets software use it, and asks that nobody
 * links to the author's own download files but offers a copy instead: the
 * release soundfont-generaluser-gs-2.0.3 of this project holds one with
 * the license text, and the sha256 pins it. S2R_SOUNDFONT_URL points tests
 * at a stand-in folder (file:// is fine). */
#define GUGS_URL "https://github.com/fthomys/ReSettlered2/releases/download/soundfont-generaluser-gs-2.0.3"
#define GUGS_FILE "GeneralUser-GS.sf2"
#define GUGS_LICENSE "GeneralUser-GS-LICENSE.txt"
#define GUGS_SIZE 32319396
#define GUGS_SHA256 "9575028c7a1f589f5770fccc8cff2734566af40cd26ed836944e9a5152688cfe"
#define GUGS_LICENSE_PAGE "https://github.com/mrbumpy409/GeneralUser-GS/blob/main/documentation/LICENSE.txt"

/* soundfont.c: the SoundFont the player chose (file), or GeneralUser GS
 * downloaded, into USER_SOUNDFONTS of data_dir under name; 0 or a
 * LAUNCH_ reason with err */
int soundfont_import(const char *data_dir, const char *file, char *name, size_t namesz, char *err, size_t errsz);
int soundfont_download(const char *data_dir, char *name, size_t namesz, char *err, size_t errsz);
/* of the running download, 0 to 1 */
float soundfont_progress(const char *data_dir);
bool has_sf2_end(const char *name);

#endif
