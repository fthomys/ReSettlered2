/* The launcher window (docs/launcher.md): what the launcher build shows
 * when it is started without a game to play, so players never need the
 * command line.
 *
 * The first start asks for the game folder, copies the game into the data
 * folder (install.c), offers to take the maps of a Die Siedler DS image
 * (dsmaps.c) and translates S2.EXE (module_tcc.c). Afterwards the window
 * is built like the game's menus: a main page on the game's main menu
 * picture with a column of buttons where the game has its own, and pages
 * for maps, settings and tools on the picture of its options page.
 * Copying and translating run on a thread of their own while the window
 * shows how far they have come; what goes wrong opens a window that wants
 * an OK. The window plays no sound.
 *
 * The game runs as a process of its own: this program, started again with
 * the window's options and -g, --gen and --launched. The window hides
 * meanwhile and reads what the game prints, so it can show a fatal error
 * or the game's own error message once the game has ended; the game's log
 * lines go on in the same resettlered.log. Like SIEDLER2.EXE, the DOS
 * starter, it starts the game again when it ends with code 2 (the main
 * menu's "Intro") or 3 (after the credits), where SIEDLER2.EXE played a
 * video in between.
 *
 * --play starts the copy at once and ends with it. This process still
 * stands around the game: S2.EXE ends with code 1 after a plain quit as
 * after an error, which whoever started it could not tell apart. The window
 * opens only to show a translation or an error. */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#ifdef __ANDROID__
#include <sys/stat.h>
#include <unistd.h>
#endif

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "host.h"
#include "launcher.h"
#include "module.h"
#include "patchlist.h"
#include "rt.h"
#include "ui.h"
#include "net.h"
#include "update.h"

typedef enum {
#ifdef __ANDROID__
    PAGE_DATA,                  /* where saves, settings and the log go */
#endif
    PAGE_WELCOME,               /* first start: no copy of the game yet */
    PAGE_COPY,
    PAGE_DS,                    /* first start: the optional Siedler DS image */
    PAGE_TRANSLATE,
    PAGE_MAIN,
    PAGE_MAPS,
    PAGE_SETTINGS,
    PAGE_PATCHES,
    PAGE_TOOLS,
    PAGE_UPDATE,
} Page;

static Page page;
static bool first_start;
/* the first start's ticks: the comfort and the game patches */
static bool comfort_ticked = true, game_ticked = false;
static bool update_asked;        /* Check for updates was pressed: say what came of it */
static char config[256];        /* the copy's version, as the name of its config */
static char data_dir[1100], game_path[1200], gen_path[1200], ds_path[1200];
static char app_dir[1100];      /* user_app_dir(): the copy, its translation, downloads */
static int ds_count, own_count;
static int saved_argc;
static char **saved_argv;
static bool play_here;          /* Android: the game runs on in this process */
static bool straight;           /* --play, with a copy to play */

/* what the last action did, under the buttons */
static char status[512];

/* the window above the page when something went wrong */
static struct {
    bool open;
    char text[512];
    char detail[1200];
    int confirm;                /* a game patch to switch on once confirmed, or -1 */
    bool notice;                /* a note, not an error: no log, the text not in red */
} modal = {.confirm = -1};

/* settings.ini keys of the launcher's own */
#define SET_LOG "log"                      /* 0 normal, 1 debug, 2 trace */
#define SET_UPDATES "update_channel"      /* update.h: 0 off, 1 stable, 2 nightly */

/* ---- texts ---- */

const char *tr(Text t)
{
    static const char *const *const tables[LANG_COUNT] = {
        [LANG_EN] = launcher_en, [LANG_DE] = launcher_de, [LANG_IT] = launcher_it,
    };
    const char *const *table = tables[language_now()];
    return table && table[t] ? table[t] : launcher_en[t];
}

static void say(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(status, sizeof status, fmt, ap);
    va_end(ap);
}

static void show_error(const char *text, const char *detail)
{
    modal.open = true;
    modal.confirm = -1;
    modal.notice = false;
    snprintf(modal.text, sizeof modal.text, "%s", text);
    snprintf(modal.detail, sizeof modal.detail, "%.1150s", detail ? detail : "");
    status[0] = 0;
    ui_drop_keys();
}

/* The build's commit time, in minutes so that it fits settings.ini's
 * numbers for good; 0 for a build outside git */
#define SET_LAST_BUILD "last_build"

static void build_date(long long minutes, char *out, size_t n)
{
    time_t t = (time_t)(minutes * 60);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(out, n, languages[language_now()].date, &tm);
}

/* Android installs an older build only after the app is removed with its
 * data kept (hasFragileUserData), the desktop over the newer one; either
 * way the data folder still holds what the newer build left, and the
 * player is told once that this is fine */
static void check_downgrade(void)
{
    long long now = rt_revision_time / 60, last = settings_get(SET_LAST_BUILD, 0);
    if (now <= 0 || now == last)
        return;
    settings_set(SET_LAST_BUILD, (int)now);
    if (now >= last)
        return;
    char was[32], is[32];
    build_date(last, was, sizeof was);
    build_date(now, is, sizeof is);
    INFO("launcher: this build (%s) is older than the one that ran last (%s)", is, was);
    modal.open = true;
    modal.confirm = -1;
    modal.notice = true;
    snprintf(modal.text, sizeof modal.text, tr(T_DOWNGRADE_TEXT), was, is);
    modal.detail[0] = 0;
}

Text launcher_reason(int r)
{
    switch (r) {
    case LAUNCH_NOT_DS: return T_NOT_DS;
    case LAUNCH_NOT_MAP: return T_NOT_MAP;
    case LAUNCH_NOT_SAVED: return T_NOT_SAVED;
    case LAUNCH_NO_EXE: return T_NO_EXE;
    case LAUNCH_UNKNOWN_EXE: return T_UNKNOWN_EXE;
    case LAUNCH_INCOMPLETE: return T_INCOMPLETE;
    case LAUNCH_NOT_SOUNDFONT: return T_NOT_SOUNDFONT;
    case LAUNCH_DOWNLOAD_FAILED: return T_DOWNLOAD_FAILED;
    default: return T_COPY_FAILED;
    }
}

static const char *edition(void)
{
    if (!strcmp(config, "s2_v151.json"))
        return tr(T_EDITION_DE);
    if (!strcmp(config, "s2_v151_en.json"))
        return tr(T_EDITION_EN);
    if (!strcmp(config, "s2_v151_gog.json"))
        return tr(T_EDITION_GOG);
    return config;
}

/* ---- the copy's folders and pictures ---- */

static void worlds_dir(char *out, size_t n)
{
    char *w = find_file(game_path, "WORLDS");
    if (w) {
        snprintf(out, n, "%s", w);
        free(w);
    } else {
        snprintf(out, n, "%s/WORLDS", game_path);
        SDL_CreateDirectory(out);
    }
}

/* The version's folder in the data folder (config "user_data": its
 * saved games and the files the game writes, HEAP.LOG among them), and
 * the name of the saved games' folder in it */
static void user_data_dirs(char *out, size_t n, char *save_name, size_t save_n)
{
    char dir[256], save[64] = "SAVE", path[1400];
    snprintf(dir, sizeof dir, "%.*s", (int)strcspn(config, "."), config);
    snprintf(path, sizeof path, "%stcc/config/%s", platform_base_dir(), config);
    uint8_t *text;
    size_t size;
    if (read_file(path, &text, &size)) {
        char err[256];
        Json *j = json_parse((const char *)text, err, sizeof err);
        const Json *ud = j ? json_get(j, "user_data") : NULL;
        const Json *d = ud ? json_get(ud, "dir") : NULL, *s = ud ? json_get(ud, "save") : NULL;
        if (d && d->type == J_STR)
            snprintf(dir, sizeof dir, "%s", d->str);
        if (s && s->type == J_STR)
            snprintf(save, sizeof save, "%s", s->str);
        if (j)
            json_free(j);
        free(text);
    }
    snprintf(out, n, "%.800s%.255s", data_dir, dir);
    snprintf(save_name, save_n, "%s", save);
}

#ifndef __ANDROID__
/* where the version keeps its saved games; Android has no file manager
 * for an app's own folders */
static void saves_dir(char *out, size_t n)
{
    char dir[1100], save[64];
    user_data_dirs(dir, sizeof dir, save, sizeof save);
    snprintf(out, n, "%s/%s", dir, save);
    SDL_CreateDirectory(out);
}
#endif

/* The game writes the heap's blocks into HEAP.LOG when it runs out; the
 * player sends resettlered.log, so its lines go there too. A HEAP.LOG
 * older than this start is from another run. */
static void log_heap_file(SDL_Time since)
{
    char dir[1100], save[64], path[1200];
    user_data_dirs(dir, sizeof dir, save, sizeof save);
    snprintf(path, sizeof path, "%s/HEAP.LOG", dir);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info) || info.modify_time < since)
        return;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        INFO("HEAP.LOG: %s", line);
    }
    fclose(f);
}

static void count_maps(void)
{
    char worlds[1300];
    worlds_dir(worlds, sizeof worlds);
    int n = 0;
    char **names = SDL_GlobDirectory(ds_path, "*.SWD", SDL_GLOB_CASEINSENSITIVE, &n);
    ds_count = names ? n : 0;
    SDL_free(names);
    n = 0;
    names = SDL_GlobDirectory(worlds, "*.SWD", SDL_GLOB_CASEINSENSITIVE, &n);
    own_count = names ? n : 0;
    SDL_free(names);
}

typedef struct {
    uint32_t *argb;
    int w, h;
} Picture;

static Picture pic_main, pic_options;   /* the game's main menu and options pages */
static int backdrop_now = -1;

static void load_picture(Picture *p, const char *name)
{
    free(p->argb);
    p->argb = NULL;
    char *gfx = find_file(game_path, "GFX");
    char *pics = gfx ? find_file(gfx, "PICS") : NULL;
    char *file = pics ? find_file(pics, name) : NULL;
    if (file)
        p->argb = lbm_load(file, &p->w, &p->h);
    if (!p->argb)
        INFO("launcher: no picture %s in the copy", name);
    free(gfx);
    free(pics);
    free(file);
}

static void load_pictures(void)
{
    load_picture(&pic_main, "SETUP010.LBM");
    load_picture(&pic_options, "SETUP013.LBM");
    backdrop_now = -1;
}

static void place_backdrop(Picture *p);

static void set_backdrop(Picture *p)
{
    place_backdrop(p);
    int which = p == &pic_main ? 1 : p == &pic_options ? 2 : 0;
    if (which == backdrop_now)
        return;
    backdrop_now = which;
    ui_backdrop(p && p->argb ? p->argb : NULL, p ? p->w : 0, p ? p->h : 0);
}

#ifndef __ANDROID__
/* in the system's file manager or viewer */
static void open_path(const char *path)
{
    if (!path || !path[0])
        return;
    /* a file URL: forward slashes, a third slash before a drive letter,
     * and everything but plain characters percent-encoded */
    char url[3 * 1400 + 16] = "file://";
    size_t k = strlen(url);
    if (path[0] != '/')
        url[k++] = '/';
    for (const unsigned char *c = (const unsigned char *)path; *c && k + 4 < sizeof url; c++) {
        if (*c == '\\') {
            url[k++] = '/';
        } else if ((*c >= 'A' && *c <= 'Z') || (*c >= 'a' && *c <= 'z') ||
                   (*c >= '0' && *c <= '9') || strchr("/-_.~:", *c)) {
            url[k++] = (char)*c;
        } else {
            snprintf(url + k, sizeof url - k, "%%%02X", *c);
            k += 3;
        }
    }
    url[k] = 0;
    if (!SDL_OpenURL(url))
        WARN("cannot open %s: %s", url, SDL_GetError());
}
#endif

/* ---- patches ---- */

/* The first start's ticks: the comfort tick gives each comfort patch its
 * default (a few, like smooth figures, start off even then), the game
 * tick switches the game patches and fixes on, and cheats stay off.
 * Unticked, every patch of the group is off. Sub-patches and values keep
 * their defaults. */
static void apply_first_patches(bool comfort, bool game)
{
    for (int id = 0; id < P_COUNT; id++) {
        const PatchDef *d = &patch_defs[id];
        if (d->parent == PATCH_NO_PARENT && !d->count)
            settings_set(d->key, d->group == PATCH_COMFORT ? comfort && d->fallback
                                 : patch_asks((PatchId)id) ? game : 0);
    }
    INFO("launcher: comfort patches %s, game patches %s", comfort ? "on" : "off", game ? "on" : "off");
}

static Text patch_name(int id)
{
    static const Text names[P_COUNT] = {
        [P_CAMERA_KEYS] = T_P_CAMERA_KEYS, [P_CAMERA_SPEED] = T_P_CAMERA_SPEED,
        [P_MIDDLE_DRAG] = T_P_MIDDLE_DRAG, [P_DRAG_BOARD] = T_P_DRAG_BOARD,
        [P_WHEEL_ZOOM] = T_P_WHEEL_ZOOM, [P_POINTER_STAYS] = T_P_POINTER_STAYS,
        [P_ACTIVITY_FOCUS] = T_P_ACTIVITY_FOCUS, [P_SMOOTH_SCROLL] = T_P_SMOOTH_SCROLL,
        [P_SMOOTH_FIGURES] = T_P_SMOOTH_FIGURES, [P_DISPLAY_PACE] = T_P_DISPLAY_PACE,
        [P_MAX_FPS] = T_P_MAX_FPS, [P_SPEED] = T_P_SPEED,
        [P_SPEED_START] = T_P_SPEED_START,
        [P_MUSIC_SHUFFLE] = T_P_MUSIC_SHUFFLE, [P_SHUFFLE_ROUNDS] = T_P_SHUFFLE_ROUNDS,
        [P_SEAFARING] = T_P_SEAFARING,
        [P_HARBOUR_SITES] = T_P_HARBOUR_SITES, [P_SHIP_FIXES] = T_P_SHIP_FIXES,
        [P_FIX_SHARE] = T_P_FIX_SHARE, [P_FIX_WANT] = T_P_FIX_WANT, [P_FIX_ANCHOR] = T_P_FIX_ANCHOR,
        [P_ALL_CHAPTERS] = T_P_ALL_CHAPTERS, [P_ALL_LANDS] = T_P_ALL_LANDS,
    };
#ifdef __ANDROID__
    if (id == P_DRAG_BOARD)
        return T_P_DRAG_BOARD_TOUCH;
    if (id == P_WHEEL_ZOOM)
        return T_P_WHEEL_ZOOM_TOUCH;
    if (id == P_SPEED)
        return T_P_SPEED_TOUCH;
#endif
    return names[id];
}

/* The label of a value: the camera's speed or the speed at start */
static void patch_value_label(int id, char *out, size_t size)
{
    int v = patch_get((PatchId)id);
    if (id == P_CAMERA_SPEED) {
        static const Text speeds[] = {T_SLOW, T_NORMAL, T_FAST};
        snprintf(out, size, tr(T_P_CAMERA_SPEED), tr(speeds[v >= 1 && v <= 3 ? v - 1 : 1]));
    } else if (id == P_MAX_FPS) {
        char n[16];
        snprintf(n, sizeof n, "%d", v);
        snprintf(out, size, tr(T_P_MAX_FPS), v > 0 ? n : tr(T_FPS_DISPLAY));
    } else {
        snprintf(out, size, tr(patch_name(id)), v);
    }
}

/* ---- copying, maps and translating, on a thread of their own ---- */

typedef enum { JOB_INSTALL, JOB_DS, JOB_MAP, JOB_TRANSLATE, JOB_SOUNDFONT, JOB_SOUNDFONT_GET } Job;

static struct {
    Job job;
    char arg[2048];
    SDL_Thread *thread;
    SDL_AtomicInt finished;
    int result;
    char err[4400];
    char name[256];             /* the DOS name of an imported map, a SoundFont's file name */
    Progress progress;
    bool play_after;            /* translating because Play was pressed */
    Page back;                  /* the page after translating */
    bool gcc_failed;            /* the game runs on TinyCC's slower code */
} work;

void file_name(const char *path, char *name, size_t namesz)
{
    bool uri = !strncmp(path, "content://", 10);
    const char *s = strrchr(path, '/');
    const char *b = uri ? NULL : strrchr(path, '\\');
    if (b && (!s || b > s))
        s = b;
    size_t n = 0;
    for (s = s ? s + 1 : path; *s && n + 1 < namesz; s++) {
        int c = (unsigned char)*s;
        if (uri && c == '%' && s[1] && s[2]) {
            char hex[3] = {s[1], s[2], 0};
            c = (int)strtol(hex, NULL, 16);
            s += 2;
        }
        name[n++] = (char)c;
        if (c == '/' || c == ':')
            n = 0;
    }
    name[n] = 0;
}

#ifdef __ANDROID__
/* fopen cannot open a content:// URI; SDL can, through the
 * ContentResolver. The file is copied into import/ beside the game's copy
 * under its own name, since map_import makes the DOS name from it. */
static const char *local_copy(const char *uri, char *out, size_t outsz, char *err, size_t errsz)
{
    if (strncmp(uri, "content://", 10))
        return uri;
    char name[256];
    file_name(uri, name, sizeof name);
    if (!*name)
        snprintf(name, sizeof name, "import.bin");
    snprintf(out, outsz, "%simport", app_dir);
    SDL_CreateDirectory(out);
    snprintf(out, outsz, "%simport/%s", app_dir, name);
    SDL_IOStream *in = SDL_IOFromFile(uri, "rb");
    SDL_IOStream *to = in ? SDL_IOFromFile(out, "wb") : NULL;
    bool ok = in && to;
    char buf[65536];
    size_t got;
    while (ok && (got = SDL_ReadIO(in, buf, sizeof buf)) > 0)
        ok = SDL_WriteIO(to, buf, got) == got;
    if (in)
        SDL_CloseIO(in);
    if (to && !SDL_CloseIO(to))
        ok = false;
    if (!ok) {
        snprintf(err, errsz, "cannot read %s: %s", uri, SDL_GetError());
        SDL_RemovePath(out);
        return NULL;
    }
    return out;
}
#endif

static int SDLCALL worker(void *data)
{
    (void)data;
    char worlds[1300];
    const char *arg = work.arg;
#ifdef __ANDROID__
    char copy[1400];
    if (work.job == JOB_DS || work.job == JOB_MAP) {
        arg = local_copy(work.arg, copy, sizeof copy, work.err, sizeof work.err);
        if (!arg) {
            work.result = work.job == JOB_DS ? LAUNCH_NOT_DS : LAUNCH_NOT_MAP;
            SDL_SetAtomicInt(&work.finished, 1);
            return 0;
        }
    }
#endif
    switch (work.job) {
    case JOB_INSTALL:
        work.result = module_install(work.arg, &work.progress, work.err, sizeof work.err);
        break;
    case JOB_DS:
        work.result = dsmaps_import(arg, ds_path, work.err, sizeof work.err);
        break;
    case JOB_MAP:
        worlds_dir(worlds, sizeof worlds);
        work.result = map_import(arg, worlds, work.name, sizeof work.name, work.err, sizeof work.err);
        break;
    case JOB_TRANSLATE:
        /* "gcc": the translation is current, only gcc's module is missing */
        work.result = strcmp(arg, "gcc") && !module_translate(game_path, gen_path, work.err, sizeof work.err)
                    ? -1 : 0;
        /* without the module the game runs on TinyCC's code, so a failed
         * build stops nothing; module_build_gcc logs why */
        work.gcc_failed = false;
        if (!work.result && module_gcc_wanted(gen_path)) {
            char err[1400];
            work.gcc_failed = !module_build_gcc(gen_path, &work.progress, err, sizeof err);
        }
        break;
    case JOB_SOUNDFONT:
        work.result = soundfont_import(data_dir, work.arg, work.name, sizeof work.name, work.err, sizeof work.err);
        break;
    case JOB_SOUNDFONT_GET:
        work.result = soundfont_download(data_dir, work.name, sizeof work.name, work.err, sizeof work.err);
        break;
    }
#ifdef __ANDROID__
    if (work.job == JOB_INSTALL)
        module_import_remove(arg);
    else if (arg != work.arg)
        SDL_RemovePath(arg);
#endif
    SDL_SetAtomicInt(&work.finished, 1);
    return 0;
}

static void start_job(Job job, const char *arg)
{
    work.job = job;
    snprintf(work.arg, sizeof work.arg, "%s", arg);
    work.err[0] = 0;
    SDL_SetAtomicInt(&work.finished, 0);
    SDL_SetAtomicInt(&work.progress.done, 0);
    SDL_SetAtomicInt(&work.progress.total, 0);
    work.thread = SDL_CreateThread(worker, "launcher work", NULL);
    if (!work.thread)
        fatal("cannot start a thread: %s", SDL_GetError());
}

static void start_game(void);

/* the name of the SoundFont General MIDI would play with, without .sf2;
 * empty when there is none */
static char soundfont[256];

static void look_for_soundfont(void)
{
    char path[1400];
    soundfont[0] = 0;
    if (!music_soundfont(first_start ? NULL : game_path, path, sizeof path))
        return;
    file_name(path, soundfont, sizeof soundfont);
    if (has_sf2_end(soundfont))
        soundfont[strlen(soundfont) - 4] = 0;
}

static void translate(bool play_after, Page back)
{
    work.play_after = play_after;
    work.back = back;
    page = PAGE_TRANSLATE;
    start_job(JOB_TRANSLATE, "");
}

/* the translation is current, gcc's module is not (docs/launcher.md, "The
 * GCC module") */
static void optimize(bool play_after, Page back)
{
    work.play_after = play_after;
    work.back = back;
    page = PAGE_TRANSLATE;
    start_job(JOB_TRANSLATE, "gcc");
}

static void job_done(void)
{
    switch (work.job) {
    case JOB_INSTALL:
        if (work.result) {
            WARN("install: %s", work.err);
            show_error(tr(launcher_reason(work.result)), work.err);
            page = first_start ? PAGE_WELCOME : PAGE_TOOLS;
            break;
        }
        module_installed(config, sizeof config);
        load_pictures();
        count_maps();
        if (first_start) {
            apply_first_patches(comfort_ticked, game_ticked);
            page = PAGE_DS;
            status[0] = 0;
        } else {
            /* another game needs its own translation, so it comes now and
             * not when the player presses Play */
            say("%s", tr(T_GAME_COPIED));
            translate(false, PAGE_MAIN);
        }
        break;
    case JOB_DS:
    case JOB_MAP:
        if (work.result < 0) {
            WARN("maps: %s", work.err);
            show_error(tr(launcher_reason(work.result)), work.err);
            break;
        }
        count_maps();
        if (work.job == JOB_DS)
            say(tr(T_DS_DONE), work.result);
        else
            say(tr(T_MAP_DONE), work.name);
        if (page == PAGE_DS)
            translate(false, PAGE_MAIN);
        break;
    case JOB_TRANSLATE:
        page = work.back;
        first_start = false;
        if (work.result) {
            WARN("%s", work.err);
            show_error(tr(T_TRANSLATE_FAILED), work.err);
            break;
        }
        if (work.back == PAGE_TOOLS)
            say("%s", tr(T_TRANSLATED));
        if (work.gcc_failed)
            say("%s", tr(T_GCC_FAILED));
        if (work.play_after)
            start_game();
        break;
    case JOB_SOUNDFONT:
    case JOB_SOUNDFONT_GET:
        if (work.result < 0) {
            WARN("soundfont: %s", work.err);
            show_error(tr(launcher_reason(work.result)), work.err);
            break;
        }
        look_for_soundfont();
        say(tr(T_SOUNDFONT_DONE), soundfont);
        break;
    }
}

static void poll_work(void)
{
    if (work.thread && SDL_GetAtomicInt(&work.finished)) {
        SDL_WaitThread(work.thread, NULL);
        work.thread = NULL;
        job_done();
    }
}

/* ---- test scripts ----
 * --script FILE, timed like the game's (runtime/platform_sdl.c):
 *   2.0 click 160 200    a click at design pixels of the 800x600 window
 *   2.5 key Tab          a key, by SDL's name for it
 *   3.0 choose PATH      the answer to the next file or folder dialog,
 *                        which then does not open
 *   4.0 shot NAME        the next frame as <--shots DIR>/NAME.png
 *   4.5 game ARGS        more options for the next start of the game, such
 *                        as a script of its own (no spaces in them)
 *   9.0 quit
 * With SDL_VIDEO_DRIVER=offscreen no window appears on the screen. */

typedef struct {
    double t;
    char action[16];
    char arg[1024];
} Step;
static Step steps[128];
static int nsteps, next_step;
static uint64_t script_start;
static char script_answer[2048];
static bool answer_pending;
static char script_game_args[1024];

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        fatal("cannot open script %s", path);
    char line[1100];
    while (fgets(line, sizeof line, f) && nsteps < (int)(sizeof steps / sizeof steps[0])) {
        Step *st = &steps[nsteps];
        int used = 0;
        if (line[0] == '#' || sscanf(line, "%lf %15s %n", &st->t, st->action, &used) < 2)
            continue;
        snprintf(st->arg, sizeof st->arg, "%s", line + used);
        st->arg[strcspn(st->arg, "\r\n")] = 0;
        nsteps++;
    }
    fclose(f);
    script_start = host_time_us();
}

/* false once the script says quit */
static bool run_script(void)
{
    double t = (host_time_us() - script_start) / 1e6;
    while (next_step < nsteps && steps[next_step].t <= t) {
        Step *st = &steps[next_step++];
        float x, y, z;
        if (!strcmp(st->action, "click") && sscanf(st->arg, "%f %f", &x, &y) == 2) {
            ui_click(x, y);
        } else if (!strcmp(st->action, "wheel") && sscanf(st->arg, "%f %f %f", &x, &y, &z) == 3) {
            ui_wheel(x, y, z);
        } else if (!strcmp(st->action, "key")) {
            ui_press(SDL_GetKeyFromName(st->arg));
        } else if (!strcmp(st->action, "choose")) {
            snprintf(script_answer, sizeof script_answer, "%s", st->arg);
            answer_pending = true;
        } else if (!strcmp(st->action, "shot") && opt_shot_dir) {
            char path[1200];
            snprintf(path, sizeof path, "%s/%s.png", opt_shot_dir, st->arg);
            ui_shot(path);
        } else if (!strcmp(st->action, "game")) {
            snprintf(script_game_args, sizeof script_game_args, "%s", st->arg);
        } else if (!strcmp(st->action, "quit")) {
            return false;
        }
    }
    return true;
}

/* ---- the system's file and folder dialogs ---- */

static struct {
    SDL_Mutex *lock;
    bool open, answered, chosen;
    Job job;                    /* what the chosen path is for */
    char path[2048];
} dialog;

/* may come on another thread */
static void SDLCALL dialog_answer(void *data, const char *const *files, int filter)
{
    (void)data;
    (void)filter;
    SDL_LockMutex(dialog.lock);
    if (files && files[0]) {
        snprintf(dialog.path, sizeof dialog.path, "%s", files[0]);
        dialog.chosen = true;
    } else if (!files) {
        WARN("the dialog failed: %s", SDL_GetError());
    }
    dialog.answered = true;
    SDL_UnlockMutex(dialog.lock);
}

static void open_dialog(Job job)
{
    static const SDL_DialogFileFilter nds[] = {{"Nintendo DS", "nds"}};
    static const SDL_DialogFileFilter maps[] = {{"Die Siedler II", "swd;wld;SWD;WLD"}};
    static const SDL_DialogFileFilter sf2[] = {{"SoundFont", "sf2;SF2"}};
    SDL_LockMutex(dialog.lock);
    dialog.open = true;
    dialog.answered = dialog.chosen = false;
    dialog.job = job;
    if (answer_pending) {
        snprintf(dialog.path, sizeof dialog.path, "%s", script_answer);
        dialog.answered = dialog.chosen = true;
        answer_pending = false;
    }
    bool answered = dialog.answered;
    SDL_UnlockMutex(dialog.lock);
    if (answered)
        return;
    if (job == JOB_INSTALL)
#ifdef __ANDROID__
        android_pick_folder(dialog_answer, NULL);
#else
        SDL_ShowOpenFolderDialog(dialog_answer, NULL, ui_window(), NULL, false);
#endif
    else if (job == JOB_DS)
        SDL_ShowOpenFileDialog(dialog_answer, NULL, ui_window(), nds, 1, NULL, false);
    else if (job == JOB_SOUNDFONT)
        SDL_ShowOpenFileDialog(dialog_answer, NULL, ui_window(), sf2, 1, NULL, false);
    else
        SDL_ShowOpenFileDialog(dialog_answer, NULL, ui_window(), maps, 1, NULL, false);
}

static void poll_dialog(void)
{
    SDL_LockMutex(dialog.lock);
    bool done = dialog.open && dialog.answered, chosen = dialog.chosen;
    if (done)
        dialog.open = false;
    SDL_UnlockMutex(dialog.lock);
    if (!done || !chosen)
        return;
    status[0] = 0;
    if (dialog.job == JOB_INSTALL)
        page = PAGE_COPY;
    start_job(dialog.job, dialog.path);
}

#ifdef __ANDROID__
/* ---- the data folder (docs/android.md, Data folder) ----
 * Asked for before anything else while none was chosen, and from Tools.
 * Android's picker and access page answer on Java's thread, under
 * dialog.lock. */
enum { WAIT_NONE, WAIT_PICK, WAIT_ACCESS };
static struct {
    bool ready;                 /* the launcher has started with its data folder */
    bool lost;                  /* the chosen folder can no longer be written */
    bool to_move;               /* the page says that the data moves along */
    bool confirm_app;           /* the warning before the data stays in the app */
    char folder[1000];          /* what the page offers */
    char source[1000], target[1000];
    int waiting;
    bool answered, granted;
    char picked[1000], pick_error[256];
    SDL_Thread *thread;
    Progress progress;          /* in files */
    SDL_AtomicInt finished;
    bool ok;
    char err[512];
} data_folder;

static void launcher_ready(void);

void android_data_picked(const char *path, const char *error)
{
    SDL_LockMutex(dialog.lock);
    snprintf(data_folder.picked, sizeof data_folder.picked, "%s", path ? path : "");
    snprintf(data_folder.pick_error, sizeof data_folder.pick_error, "%s", error ? error : "");
    data_folder.answered = true;
    SDL_UnlockMutex(dialog.lock);
}

void android_access_done(bool granted)
{
    SDL_LockMutex(dialog.lock);
    data_folder.granted = granted;
    data_folder.answered = true;
    SDL_UnlockMutex(dialog.lock);
}

static void wait_for(int what)
{
    SDL_LockMutex(dialog.lock);
    data_folder.waiting = what;
    data_folder.answered = false;
    SDL_UnlockMutex(dialog.lock);
}

static int SDLCALL data_worker(void *arg)
{
    (void)arg;
    data_folder.ok = android_move_data(data_folder.source, data_folder.target, &data_folder.progress,
                                       data_folder.err, sizeof data_folder.err);
    SDL_SetAtomicInt(&data_folder.finished, 1);
    return 0;
}

static bool same_dir(const char *a, const char *b)
{
    struct stat sa, sb;
    return !stat(a, &sa) && !stat(b, &sb) && sa.st_dev == sb.st_dev && sa.st_ino == sb.st_ino;
}

static bool in_app(const char *dir)
{
    return same_dir(dir, SDL_GetAndroidInternalStoragePath());
}

/* a folder as the player reads it, without the slash at its end */
static void folder_name(char *out, size_t n, const char *dir)
{
    size_t k = strlen(dir);
    while (k > 1 && dir[k - 1] == '/')
        k--;
    snprintf(out, n, "%.*s", (int)k, dir);
}

static void open_data_page(void)
{
    char chosen[1000];
    bool usable = android_data_folder(chosen, sizeof chosen);
    /* a --user-dir of a test counts as chosen */
    data_folder.ready = !in_app(data_dir) || (usable && same_dir(chosen, data_dir));
    data_folder.lost = !usable && chosen[0];
    data_folder.confirm_app = false;
    if (chosen[0] && !in_app(chosen))
        snprintf(data_folder.folder, sizeof data_folder.folder, "%s", chosen);
    else
        android_default_data_folder(data_folder.folder, sizeof data_folder.folder);
    data_folder.to_move = !same_dir(data_folder.folder, data_dir) && android_holds_data(data_dir);
    status[0] = 0;
    page = PAGE_DATA;
}

static void data_moved(void)
{
    char old[1000], now[1000];
    folder_name(old, sizeof old, data_dir);
    snprintf(now, sizeof now, "%s", data_folder.target);
    user_dir_set(now);
    snprintf(data_dir, sizeof data_dir, "%s", user_dir());
    snprintf(ds_path, sizeof ds_path, "%sdsmaps", data_dir);
    if (!rt_log_move(data_dir))
        WARN("launcher: the log stays in %s", old);
    if (!android_keep_data_folder(now))
        WARN("launcher: cannot remember the data folder %s", now);
    /* an old folder in shared storage goes once nothing is left in it */
    if (!in_app(old) && !same_dir(old, now))
        rmdir(old);
    settings_load();
    language_load();
    if (data_folder.ready) {
        INFO("launcher: data folder %s", now);
        page = PAGE_TOOLS;
        return;
    }
    data_folder.ready = true;
    launcher_ready();
}

static void start_move(const char *path)
{
    snprintf(data_folder.target, sizeof data_folder.target, "%s", path);
    if (same_dir(path, data_dir)) {
        data_moved();
        return;
    }
    folder_name(data_folder.source, sizeof data_folder.source, data_dir);
    SDL_SetAtomicInt(&data_folder.progress.done, 0);
    SDL_SetAtomicInt(&data_folder.progress.total, 0);
    SDL_SetAtomicInt(&data_folder.finished, 0);
    data_folder.thread = SDL_CreateThread(data_worker, "data folder", NULL);
    if (!data_folder.thread)
        show_error(tr(T_DATA_FAILED), SDL_GetError());
}

/* path becomes the data folder once Android allows writing there */
static void use_data_folder(const char *path)
{
    snprintf(data_folder.target, sizeof data_folder.target, "%s", path);
    if (!android_data_access()) {
        wait_for(WAIT_ACCESS);
        android_ask_access();
        return;
    }
    if (!SDL_CreateDirectory(path)) {
        show_error(tr(T_DATA_FAILED), SDL_GetError());
        return;
    }
    if (!same_dir(path, data_dir) && !android_folder_free(path)) {
        show_error(tr(T_DATA_OCCUPIED), path);
        return;
    }
    start_move(path);
}

static void poll_data(void)
{
    /* the access page can come back without an answer; the permission tells */
    bool allowed = data_folder.waiting == WAIT_ACCESS && android_data_access();
    SDL_LockMutex(dialog.lock);
    if (allowed && !data_folder.answered)
        data_folder.answered = data_folder.granted = true;
    int waited = data_folder.answered ? data_folder.waiting : WAIT_NONE;
    if (waited)
        data_folder.waiting = WAIT_NONE;
    bool granted = data_folder.granted;
    char picked[1000], error[256];
    snprintf(picked, sizeof picked, "%s", data_folder.picked);
    snprintf(error, sizeof error, "%s", data_folder.pick_error);
    SDL_UnlockMutex(dialog.lock);
    if (waited == WAIT_PICK && error[0]) {
        show_error(tr(T_DATA_REMOTE), strcmp(error, "remote") ? error : NULL);
    } else if (waited == WAIT_PICK && picked[0]) {
        snprintf(data_folder.folder, sizeof data_folder.folder, "%s", picked);
        data_folder.lost = false;
        use_data_folder(picked);
    }
    if (waited == WAIT_ACCESS) {
        char target[1000];
        snprintf(target, sizeof target, "%s", data_folder.target);
        if (granted)
            use_data_folder(target);
        else
            show_error(tr(T_DATA_ACCESS), NULL);
    }
    if (data_folder.thread && SDL_GetAtomicInt(&data_folder.finished)) {
        SDL_WaitThread(data_folder.thread, NULL);
        data_folder.thread = NULL;
        if (data_folder.ok)
            data_moved();
        else
            show_error(tr(T_DATA_FAILED), data_folder.err);
    }
}
#endif

/* ---- the game ---- */

/* opened late after --play */
static void show_window(void)
{
    if (!ui_window()) {
        if (!ui_open("ReSettlered II"))
            fatal("cannot open the launcher window: %s", SDL_GetError());
        if (straight)
            load_pictures();
        return;
    }
    SDL_ShowWindow(ui_window());
    SDL_RaiseWindow(ui_window());
}

static struct {
    SDL_Process *proc;
    SDL_IOStream *out;
    uint64_t started;
    char line[1024];
    size_t len;
    char fatal_msg[1024];       /* the runtime's fatal error */
    char game_msg[1024];        /* the game's own error lines */
    bool outer_error;           /* the game gave up ("OUTER MAIN LOOP ERROR") */
    SDL_Time started_at;        /* wall clock, for the age of HEAP.LOG */
} child;

static void game_line(const char *s)
{
    if (!strncmp(s, "[fatal] ", 8)) {
        if (!child.fatal_msg[0])
            snprintf(child.fatal_msg, sizeof child.fatal_msg, "%.1000s", s + 8);
        return;
    }
    /* the runtime's log lines are in the log already, and so is the
     * state fatal() adds in indented lines */
    if (s[0] == '[' || s[0] == ' ' || !s[0])
        return;
    /* the game prints to the DOS console, which reaches only this pipe */
    INFO("game: %s", s);
    /* "CRITICAL ERROR: FILE::RESET: ..." says what failed, and "OUTER MAIN
     * LOOP ERROR: ..." that the game gave up (docs/game-notes.md) */
    if (strstr(s, "CRITICAL ERROR") || strstr(s, "OUTER MAIN LOOP ERROR")) {
        size_t k = strlen(child.game_msg);
        snprintf(child.game_msg + k, sizeof child.game_msg - k, "%s%.500s", k ? "\n" : "", s);
    }
    if (strstr(s, "OUTER MAIN LOOP ERROR"))
        child.outer_error = true;
}

static void read_game(void)
{
    char buf[4096];
    size_t n;
    while ((n = SDL_ReadIO(child.out, buf, sizeof buf)) > 0) {
        for (size_t i = 0; i < n; i++) {
            if (buf[i] == '\n' || buf[i] == '\r') {
                child.line[child.len] = 0;
                game_line(child.line);
                child.len = 0;
            } else if (child.len + 1 < sizeof child.line) {
                child.line[child.len++] = buf[i];
            }
        }
    }
}

static void start_game(void)
{
#ifdef __ANDROID__
    /* as the -v the other systems pass the game below */
    play_here = true;
    int setting = settings_get(SET_LOG, 0);
    if (setting > 0 && setting <= 2)
        log_level = LOG_INFO + setting;
    return;
#endif
    /* the window's own options go along but its test script, which after
     * --play is the game's; the game's arguments stay last */
    const char *args[96];
    int n = 0, i;
    for (i = 0; i < saved_argc && n < 76; i++) {
        if (!strcmp(saved_argv[i], "--"))
            break;
        if (!strcmp(saved_argv[i], "--play"))
            continue;
        if (!strcmp(saved_argv[i], "--script") && !straight) {
            i++;
            continue;
        }
        args[n++] = saved_argv[i];
    }
    args[n++] = "-g";
    args[n++] = game_path;
    args[n++] = "--gen";
    args[n++] = gen_path;
    args[n++] = "--launched";
    /* the log setting: -v -v puts debug lines into the log, a third
     * trace lines */
    int log = settings_get(SET_LOG, 0);
    for (int k = 0; log > 0 && log <= 2 && k <= log; k++)
        args[n++] = "-v";
    static char extra[sizeof script_game_args];
    snprintf(extra, sizeof extra, "%s", script_game_args);
    script_game_args[0] = 0;
    for (char *a = strtok(extra, " "); a && n < 88; a = strtok(NULL, " "))
        args[n++] = a;
    for (; i < saved_argc && n < 94; i++)
        args[n++] = saved_argv[i];
    args[n] = NULL;
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
    child.proc = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!child.proc) {
        WARN("cannot start the game: %s", SDL_GetError());
        show_error(tr(T_GAME_NOT_STARTED), SDL_GetError());
        return;
    }
    INFO("started the game");
#ifdef _WIN32
    host_pass_focus((unsigned)SDL_GetNumberProperty(SDL_GetProcessProperties(child.proc),
                                                    SDL_PROP_PROCESS_PID_NUMBER, 0));
#endif
    child.out = SDL_GetProcessOutput(child.proc);
    child.started = host_time_us();
    /* a second early, since file times can be coarse */
    if (SDL_GetCurrentTime(&child.started_at))
        child.started_at -= SDL_NS_PER_SECOND;
    else
        child.started_at = 0;
    child.len = 0;
    child.fatal_msg[0] = child.game_msg[0] = 0;
    child.outer_error = false;
    status[0] = 0;
    if (ui_window())
        SDL_HideWindow(ui_window());
}

static void game_ended(int code)
{
    INFO("the game ended with code %d", code);
    /* The game process wrote its own changes to settings.ini (zoom,
     * speed, the Patches page, fullscreen); without reading them back,
     * the next switch in this window would write the old copy over them. */
    settings_load();
    /* An exit right after the start would only repeat. */
    bool ran = host_time_us() - child.started > 3000000;
    if ((code == 2 || code == 3) && ran && !child.fatal_msg[0]) {
        start_game();
        if (child.proc)
            return;
    }
    if (!straight)
        show_window();
    char text[256];
    if (child.fatal_msg[0]) {
        show_error(tr(T_GAME_FAILED), child.fatal_msg);
    } else if (child.outer_error) {
        if (strstr(child.game_msg, "HEAP"))
            log_heap_file(child.started_at);
        show_error(tr(T_GAME_FAILED), child.game_msg);
    } else if (code < 0 || code > 3) {
        snprintf(text, sizeof text, tr(T_GAME_CRASHED), code);
        show_error(text, tr(T_SEE_LOG));
    }
}

static void poll_game(void)
{
    if (!child.proc)
        return;
    read_game();
    int code = -1;
    if (!SDL_WaitProcess(child.proc, false, &code))
        return;
    read_game();
    if (child.len) {
        child.line[child.len] = 0;
        game_line(child.line);
        child.len = 0;
    }
    SDL_DestroyProcess(child.proc);
    child.proc = NULL;
    game_ended(code);
}

static void play(void)
{
    /* an older build took a folder with files missing without a word */
    char missing[400];
    if (!module_complete(game_path, missing, sizeof missing)) {
        WARN("the copy of the game lacks %s", missing);
        show_error(tr(T_CHECK_BAD), missing);
        return;
    }
    if (!module_translated(game_path, gen_path))
        translate(true, PAGE_MAIN);
    else if (module_gcc_wanted(gen_path))
        optimize(true, PAGE_MAIN);
    else
        start_game();
}

/* ---- updates (update.c) ---- */

static void poll_update(bool *quit)
{
    static UpdateState last = UPD_IDLE;
    UpdateState s = update_state();
    if (s == last)
        return;
    last = s;
    if (s == UPD_RESTART) {
        /* the installer or the new program takes over */
        *quit = true;
    } else if (s == UPD_FAILED && page == PAGE_UPDATE) {
        page = PAGE_MAIN;
        show_error(tr(T_UPDATE_FAILED), update_error());
    } else if (update_asked && (s == UPD_CURRENT || s == UPD_FAILED || s == UPD_AVAILABLE)) {
        update_asked = false;
        if (s == UPD_CURRENT)
            say("%s", tr(T_UPDATE_NONE));
        else if (s == UPD_FAILED)
            say("%s", tr(T_UPDATE_CHECK_FAILED));
        else
            say(tr(T_UPDATE_AVAILABLE), update_version());
    }
}

/* ---- the pages ---- */

static bool busy(void)
{
#ifdef __ANDROID__
    if (data_folder.thread || data_folder.waiting)
        return true;
#endif
    return work.thread || dialog.open;
}

/* Two layouts: a computer's window of UI_W x UI_H, and a phone's screen
 * (ui_compact), twice as wide as high, where a finger has to hit the
 * buttons: those are 46 design pixels high there, about 9 mm. */
static struct {
    bool phone;
    float w, h, btn;
    float win_x, win_y, win_w, win_h;   /* the first start's framed window */
    float panel;                        /* the phone's main menu, left of the picture */
} L;

static void layout(void)
{
    L.phone = ui_compact();
    L.w = ui_width();
    L.h = ui_height();
    if (L.phone) {
        L.btn = 46;
        L.win_x = 24;
        L.win_y = 12;
        L.win_w = L.w - 48;
        L.win_h = L.h - 24;
        L.panel = SDL_max(300.f, L.w - L.h * 4 / 3);
    } else {
        L.btn = 36;
        L.win_x = 60;
        L.win_y = 132;
        L.win_w = 680;
        L.win_h = 440;
        L.panel = 0;
    }
}

#define IN_X (L.win_x + 30)
#define IN_W (L.win_w - 60)
#define BTN_Y (L.win_y + L.win_h - 30 - L.btn)

/* On a phone the main menu's picture stands right of the buttons, whole,
 * and moves further right where the name above the buttons is wider than
 * their column; its right edge then leaves the screen. */
static float main_picture_x(void)
{
    return SDL_max(L.w - L.h * 4 / 3, 28 + ui_title_width("ReSettlered II") + 12);
}

/* the game's pictures are 4:3: on a phone the main menu's stands right
 * of the buttons, whole, and the options picture fills the screen */
static void place_backdrop(Picture *p)
{
    if (!L.phone) {
        ui_backdrop_at(0, 0, UI_W, UI_H);
    } else if (p == &pic_main) {
        ui_backdrop_at(main_picture_x(), 0, L.h * 4 / 3, L.h);
    } else {
        float w = L.w, h = L.w * 3 / 4;
        if (h < L.h) {
            h = L.h;
            w = h * 4 / 3;
        }
        ui_backdrop_at((L.w - w) / 2, (L.h - h) / 2, w, h);
    }
}

static bool language_open;

static const char *language_label(void)
{
    static char label[80];
    snprintf(label, sizeof label, tr(T_SET_LANGUAGE), languages[language_now()].name);
    return label;
}

static void language_button(float x, float y, float w, float h)
{
    if (ui_button(x, y, w, h, language_label(), BUTTON_GREEN) && !busy())
        language_open = true;
}

/* the window with the languages, above the page like an error */
static void draw_languages(void)
{
    ui_dim();
    ui_block(false);
    int n = LANG_COUNT;
    float pw = L.phone ? L.w : UI_W, ph = L.phone ? L.h : UI_H;
    float bh = L.phone ? L.btn : 34, step = bh + 10, w = L.phone ? 420 : 340;
    float h = 70 + n * step + 10 + bh + 30;
    float x = (pw - w) / 2, y0 = (ph - h) / 2;
    float y = ui_frame(x, y0, w, h, tr(T_LANGUAGE_TITLE)) + 10;
    for (int i = 0; i < n; i++, y += step) {
        char label[80];
        /* the language in use is marked */
        snprintf(label, sizeof label, i == language_now() ? "> %s <" : "%s", languages[i].name);
        if (ui_button(x + 30, y, w - 60, bh, label, BUTTON_GREEN)) {
            language_choose(i);
            language_open = false;
        }
    }
    if (ui_button(x + 30, y0 + h - 30 - bh, w - 60, bh, tr(T_BACK), BUTTON_RED) ||
        ui_key(SDLK_ESCAPE))
        language_open = false;
}

/* The SoundFont window, above the settings: GeneralUser GS from the net,
 * with what its license says, or a file of the player's own */
static bool soundfont_open;

static void draw_soundfont_window(void)
{
    ui_dim();
    ui_block(false);
    float pw = L.phone ? L.w : UI_W, ph = L.phone ? L.h : UI_H;
    float w = L.phone ? SDL_min(L.w - 48, 760.f) : 600, bh = L.phone ? L.btn : 34, gap = 10;
    float tw = w - 60, bw = (tw - gap) / 2;
    const char *text = tr(T_SF_TEXT);
    float h = 70 + ui_paragraph_height(FONT_BODY, tw, text) + 16 + 2 * bh + gap + 30;
    float x = (pw - w) / 2, y0 = SDL_max(4.f, (ph - h) / 2);
    float y = ui_frame(x, y0, w, h, tr(T_SF_TITLE)) + 10;
    y += ui_paragraph(FONT_BODY, x + 30, y, tw, UI_TEXT, text) + 16;
    if (ui_button(x + 30, y, bw, bh, tr(T_SF_DOWNLOAD), BUTTON_GREEN)) {
        soundfont_open = false;
        status[0] = 0;
        start_job(JOB_SOUNDFONT_GET, "");
    }
    if (ui_button(x + 30 + bw + gap, y, bw, bh, tr(T_SF_CHOOSE), BUTTON_GREEN)) {
        soundfont_open = false;
        open_dialog(JOB_SOUNDFONT);
    }
    y += bh + gap;
    if (ui_button(x + 30, y, bw, bh, tr(T_SF_LICENSE), BUTTON_GREEN) && !SDL_OpenURL(GUGS_LICENSE_PAGE))
        WARN("cannot open %s: %s", GUGS_LICENSE_PAGE, SDL_GetError());
    if (ui_button(x + 30 + bw + gap, y, bw, bh, tr(T_CANCEL), BUTTON_RED) || ui_key(SDLK_ESCAPE))
        soundfont_open = false;
}

/* The other games recompiled the way this one is, in the window the main
 * page's corner button opens. A project joins the list here. */
static const struct {
    const char *name;           /* in the sans: the blackletter's I reads as J */
    Text about;
    const char *url;
} projects[] = {
    {"ReSettlered IV", T_PROJECT_S4, "https://github.com/fthomys/ReSettlered4"},
};
static bool projects_open;
#define PROJECT_URL "https://github.com/fthomys/ReSettlered2"
#define DISCORD_URL "https://discord.gg/8hA4rgVzBG"

static void draw_projects(void)
{
    ui_dim();
    ui_block(false);
    int n = (int)(sizeof projects / sizeof projects[0]);
    float pw = L.phone ? L.w : UI_W, ph = L.phone ? L.h : UI_H;
    float w = L.phone ? SDL_min(L.w - 48, 760.f) : 600, bh = L.phone ? L.btn : 34;
    float tw = w - 60, bw = L.phone ? 260 : 220, gap = 18;
    float h = 70 + bh + 30;
    for (int i = 0; i < n; i++)
        h += bh + 6 + ui_paragraph_height(FONT_BODY, tw, tr(projects[i].about)) + gap;
    float x = (pw - w) / 2, y0 = SDL_max(4.f, (ph - h) / 2);
    float y = ui_frame(x, y0, w, h, tr(T_PROJECTS_TITLE)) + 10;
    /* each project's name and button share a row, its text below; the
     * buttons line up with Back at the right */
    for (int i = 0; i < n; i++) {
        ui_gold(FONT_BODY, x + 30, y + (bh - ui_line_height(FONT_BODY)) / 2, projects[i].name);
        if (ui_button(x + w - 30 - bw, y, bw, bh, tr(T_PROJECT_OPEN), BUTTON_GREEN) &&
            !SDL_OpenURL(projects[i].url))
            WARN("cannot open %s: %s", projects[i].url, SDL_GetError());
        y += bh + 6;
        y += ui_paragraph(FONT_BODY, x + 30, y, tw, UI_TEXT, tr(projects[i].about)) + gap;
    }
    if (ui_button(x + w - 30 - bw, y0 + h - 30 - bh, bw, bh, tr(T_BACK), BUTTON_RED) || ui_key(SDLK_ESCAPE))
        projects_open = false;
}

/* the first start's logo and name above its window; a phone has no room */
static void header(void)
{
    if (L.phone)
        return;
    ui_logo(40, 22, 88);
    ui_title(138, 22, "ReSettlered II");
    ui_text(FONT_BODY, 144, 90, UI_MUTED, tr(T_SUBTITLE));
    language_button(UI_W - 40 - 190, 34, 190, 30);
}

static void show_status(float x, float y, float w)
{
    if (status[0])
        ui_paragraph(FONT_BODY, x, y, w, UI_GOLD, status);
}

static const char *comfort_hint(void)
{
#ifdef __ANDROID__
    return tr(T_COMFORT_HINT_TOUCH);
#else
    return tr(T_COMFORT_HINT);
#endif
}

static const char *welcome_copy(void)
{
#ifdef __ANDROID__
    return tr(T_WELCOME_COPY_APP);
#else
    return tr(T_WELCOME_COPY);
#endif
}

/* the heights the welcome page's two blocks take at width w */
static float welcome_text_height(UiFont f, float w)
{
    return 12 + ui_paragraph_height(f, w, tr(T_WELCOME_TEXT)) + 18 +
           ui_paragraph_height(f, w, welcome_copy());
}

static float welcome_ticks_height(float w)
{
    return 2 * 28 + 10 + ui_paragraph_height(FONT_SMALL, w - 30, comfort_hint()) +
           ui_paragraph_height(FONT_SMALL, w - 30, tr(T_GAME_HINT));
}

static void page_welcome(bool *quit)
{
    header();
    /* On the desktop this page holds the most text, and the note under the
     * game patches ran into the buttons; its window reaches further down
     * than the others, and the buttons with it. A phone has its own
     * layout below. */
    float wh = L.phone ? L.win_h : L.win_h + 20;
    float by = L.win_y + wh - 30 - L.btn;
    float top = ui_frame(L.win_x, L.win_y, L.win_w, wh, tr(T_WELCOME_TITLE));
    /* A phone is too low for everything in one column: the texts go left,
     * the ticks with their notes right, split where the taller of the two
     * comes out lowest, and in the small font when the body font does not
     * fit above the buttons (a 16:9 screen is narrower than a 20:9 one). */
    float tx = IN_X, tw = IN_W, cx = IN_X, cw = IN_W;
    UiFont font = FONT_BODY;
    if (L.phone) {
        const float gap = 32, room = BTN_Y - 10 - top;
        float best = 1e9f, best_share = 0.5f;
        for (int f = 0; f < 2 && best > room; f++) {
            font = f ? FONT_SMALL : FONT_BODY;
            best = 1e9f;
            for (float share = 0.3f; share <= 0.651f; share += 0.025f) {
                float w = (IN_W - gap) * share;
                float h = SDL_max(welcome_text_height(font, w), welcome_ticks_height(IN_W - gap - w));
                if (h < best) {
                    best = h;
                    best_share = share;
                }
            }
        }
        tw = (IN_W - gap) * best_share;
        cx = IN_X + tw + gap;
        cw = IN_W - tw - gap;
    }
    float y = top;
    y += 12 + ui_paragraph(font, tx, y, tw, UI_TEXT, tr(T_WELCOME_TEXT));
    y += 18 + ui_paragraph(font, tx, y, tw, UI_TEXT, welcome_copy());
    if (L.phone)
        y = top;
    ui_checkbox(cx, y, cw, tr(T_COMFORT_PATCHES), &comfort_ticked);
    y += 28;
    y += 10 + ui_paragraph(FONT_SMALL, cx + 30, y, cw - 30, UI_MUTED, comfort_hint());
    ui_checkbox(cx, y, cw, tr(T_GAME_PATCHES), &game_ticked);
    y += 28;
    ui_paragraph(FONT_SMALL, cx + 30, y, cw - 30, UI_MUTED, tr(T_GAME_HINT));
    bool b = busy();
    /* a phone shares the row between three buttons */
    float bw = L.phone ? (IN_W - 2 * 16) / 3 : 0;
    if (ui_button(IN_X, by, L.phone ? bw : 180, L.btn, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE))
        *quit = true;
    if (L.phone)
        language_button(IN_X + bw + 16, by, bw, L.btn);
    float fw = L.phone ? bw : 260;
    if ((ui_button(IN_X + IN_W - fw, by, fw, L.btn, tr(T_CHOOSE_FOLDER), BUTTON_GREEN) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog(JOB_INSTALL);
}

static void page_copy(void)
{
    header();
    float y = ui_frame(L.win_x, L.win_y, L.win_w, L.win_h, tr(T_COPY_TITLE));
    char line[2400];
    snprintf(line, sizeof line, tr(T_COPY_FROM), work.arg);
    y += 16 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_MUTED, line);
    int done = SDL_GetAtomicInt(&work.progress.done), total = SDL_GetAtomicInt(&work.progress.total);
    ui_progress(IN_X, y + 10, IN_W, 28, total > 0 ? (float)done / total : -1);
    if (total > 0) {
        snprintf(line, sizeof line, tr(T_COPY_AMOUNT), done >> 10, (total + 1023) >> 10);
        ui_text(FONT_SMALL, IN_X, y + 48, UI_MUTED, line);
    }
}

static void page_ds(void)
{
    header();
    float y = ui_frame(L.win_x, L.win_y, L.win_w, L.win_h, tr(T_DS_TITLE));
    y += 14 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, tr(T_DS_TEXT));
    show_status(IN_X, y, IN_W);
    bool b = busy();
    if (b)
        ui_progress(IN_X, BTN_Y - 40, IN_W, 16, -1);
    if ((ui_button(IN_X + IN_W - 480, BTN_Y, 200, L.btn, tr(T_SKIP), BUTTON_GREEN) || ui_key(SDLK_ESCAPE)) && !b) {
        status[0] = 0;
        translate(false, PAGE_MAIN);
    }
    if ((ui_button(IN_X + IN_W - 260, BTN_Y, 260, L.btn, tr(T_DS_CHOOSE), BUTTON_GREEN) ||
         ui_key(SDLK_RETURN)) && !b)
        open_dialog(JOB_DS);
}

#ifdef __ANDROID__
/* Where saves, settings and the log go, before the first start's welcome
 * and from Tools; with the warning in its place before the data stays in
 * the app. Two rows of buttons on a phone's three columns. */
static void page_data(bool *quit)
{
    header();
    float top = ui_frame(L.win_x, L.win_y, L.win_w, L.win_h, tr(T_DATA_TITLE));
    float bw = L.phone ? (IN_W - 2 * 16) / 3 : 200, row = BTN_Y - L.btn - 10;
    bool confirm = data_folder.confirm_app, moving = data_folder.thread != NULL;
    char text[1600], folder[1300] = "";
    if (confirm) {
        snprintf(text, sizeof text, "%s", tr(T_DATA_APP_WARN));
    } else {
        snprintf(text, sizeof text, "%s%s%s", tr(T_DATA_TEXT), data_folder.to_move ? " " : "",
                 data_folder.to_move ? tr(T_DATA_MOVE) : "");
        snprintf(folder, sizeof folder, tr(data_folder.lost ? T_DATA_LOST : T_DATA_AT), data_folder.folder);
    }
    /* the small font when the body font would reach the buttons */
    UiFont font = FONT_BODY;
    for (int f = 0; f < 2; f++) {
        font = f ? FONT_SMALL : FONT_BODY;
        float h = ui_paragraph_height(font, IN_W, text) + 14 +
                  (folder[0] ? ui_paragraph_height(font, IN_W, folder) + 14 : 0) + (moving ? 44 : 0);
        if (top + h <= (confirm ? BTN_Y : row) - 10)
            break;
    }
    float y = top;
    y += 14 + ui_paragraph(font, IN_X, y, IN_W, UI_TEXT, text);
    if (folder[0])
        y += 14 + ui_paragraph(font, IN_X, y, IN_W, data_folder.lost ? UI_ERROR : UI_GOLD, folder);
    if (moving) {
        int done = SDL_GetAtomicInt(&data_folder.progress.done), total = SDL_GetAtomicInt(&data_folder.progress.total);
        ui_text(FONT_SMALL, IN_X, y, UI_MUTED, tr(T_DATA_MOVING));
        ui_progress(IN_X, y + 24, IN_W, 16, total > 0 ? (float)done / total : -1);
    }
    bool b = busy();
    if (confirm) {
        if ((ui_button(IN_X, BTN_Y, bw, L.btn, tr(T_BACK), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !b)
            data_folder.confirm_app = false;
        if ((ui_button(IN_X + IN_W - bw, BTN_Y, bw, L.btn, tr(T_DATA_APP_USE), BUTTON_GREEN) ||
             ui_key(SDLK_RETURN)) && !b)
            start_move(SDL_GetAndroidInternalStoragePath());
        return;
    }
    /* kept in the app already, the page offers only folders outside it */
    if (!(data_folder.ready && in_app(data_dir)) &&
        ui_button(IN_X, row, bw, L.btn, tr(T_DATA_APP), BUTTON_GREEN) && !b)
        data_folder.confirm_app = true;
    if (ui_button(IN_X + IN_W - bw, row, bw, L.btn, tr(T_DATA_PICK), BUTTON_GREEN) && !b) {
        wait_for(WAIT_PICK);
        android_pick_data();
    }
    if ((ui_button(IN_X, BTN_Y, bw, L.btn, tr(data_folder.ready ? T_BACK : T_QUIT), BUTTON_RED) ||
         ui_key(SDLK_ESCAPE)) && !b) {
        if (data_folder.ready)
            page = PAGE_TOOLS;
        else
            *quit = true;
    }
    if (!data_folder.ready && L.phone)
        language_button(IN_X + bw + 16, BTN_Y, bw, L.btn);
    if ((ui_button(IN_X + IN_W - bw, BTN_Y, bw, L.btn, tr(T_DATA_USE), BUTTON_GREEN) || ui_key(SDLK_RETURN)) && !b)
        use_data_folder(data_folder.folder);
}
#endif

/* a window over the main menu's picture while something runs */
static float busy_window(Text title, const char *text)
{
    float x = L.phone ? 60 : 130, w = L.phone ? L.w - 120 : UI_W - 260;
    float y = ui_frame(x, L.phone ? (L.h - 220) / 2 : 190, w, 220, tr(title));
    return y + 10 + ui_paragraph(FONT_BODY, x + 30, y, w - 60, UI_TEXT, text);
}

static void page_translate(void)
{
    /* gcc's step counts its files; the translation has no count */
    int total = SDL_GetAtomicInt(&work.progress.total), done = SDL_GetAtomicInt(&work.progress.done);
    Text title = total > 0 ? T_GCC_TITLE : T_TRANSLATE_TITLE;
    char text[400];
    if (total > 0)
        snprintf(text, sizeof text, tr(T_GCC_TEXT), done, total);
    else
        snprintf(text, sizeof text, "%s", tr(T_TRANSLATE_TEXT));
    float fraction = total > 0 ? (float)done / (float)total : -1;
    if (first_start) {
        header();
        float y = ui_frame(L.win_x, L.win_y, L.win_w, L.win_h, tr(title));
        y += 14 + ui_paragraph(FONT_BODY, IN_X, y, IN_W, UI_TEXT, text);
        ui_progress(IN_X, y + 16, IN_W, 28, fraction);
        return;
    }
    /* later, over the game's picture */
    set_backdrop(&pic_main);
    float y = busy_window(title, text);
    float x = L.phone ? 90 : 160;
    ui_progress(x, y + 6, (L.phone ? L.w : UI_W) - 2 * x, 22, fraction);
}

static void page_update(void)
{
    set_backdrop(&pic_main);
    char text[400];
    snprintf(text, sizeof text, tr(T_UPDATE_TEXT), update_version());
    float y = busy_window(T_UPDATE_TITLE, text);
    float x = L.phone ? 90 : 160;
    ui_progress(x, y + 6, (L.phone ? L.w : UI_W) - 2 * x, 22, update_progress());
}

/* The game's main menu: buttons 200 by 20 from 60,140, 30 apart, the red
 * one at 380 (docs/game-notes.md), here in design pixels. A phone has the
 * column on stone left of the picture, with larger buttons. */
#define COL_X (L.phone ? 28 : 60 * UI_GAME)
#define COL_Y (L.phone ? 80 : 140 * UI_GAME)
#define COL_W (L.phone ? L.panel - 56 : 200 * UI_GAME)
#define COL_H (L.phone ? L.btn : 21 * UI_GAME)
#define COL_STEP (L.phone ? L.btn + 4 : 30 * UI_GAME)
#define COL_QUIT (L.phone ? COL_Y + 5 * COL_STEP : 380 * UI_GAME)

static void bottom_lines(void)
{
    char v[160];
    snprintf(v, sizeof v, "ReSettlered II - %s %s - %s", rt_platform, rt_arch, rt_version);
    /* on a phone the column holds five buttons and Quit, so the lines go
     * onto the foot of the picture */
    float x = L.phone ? main_picture_x() + 16 : COL_X;
    float y = L.phone ? L.h - 46 : 448 * UI_GAME, step = L.phone ? 20 : 16 * UI_GAME;
    ui_gold(FONT_SMALL, x, y, v);
    ui_gold(FONT_SMALL, x, y + step, edition());
}

static void page_main(bool *quit)
{
    set_backdrop(&pic_main);
    float px = L.phone ? main_picture_x() : 0;
    if (L.phone) {
        /* the logo beside it would push the name into the picture */
        ui_title(COL_X, 8, "ReSettlered II");
    }
    /* the English pictures leave the title to the game, which writes it */
    if (strcmp(config, "s2_v151.json"))
        ui_gold(FONT_PAGE, px + (L.phone ? 30 : 48 * UI_GAME), L.phone ? 20 : 46 * UI_GAME,
                "The Settlers II Gold Edition");
    bool b = busy();
    if ((ui_button(COL_X, COL_Y, COL_W, COL_H, tr(T_PLAY), BUTTON_GREEN) || ui_key(SDLK_RETURN)) && !b)
        play();
    if (ui_button(COL_X, COL_Y + COL_STEP, COL_W, COL_H, tr(T_MAPS), BUTTON_GREEN) && !b) {
        status[0] = 0;
        page = PAGE_MAPS;
    }
    if (ui_button(COL_X, COL_Y + 2 * COL_STEP, COL_W, COL_H, tr(T_SETTINGS), BUTTON_GREEN) && !b) {
        status[0] = 0;
        look_for_soundfont();
        page = PAGE_SETTINGS;
    }
    if (ui_button(COL_X, COL_Y + 3 * COL_STEP, COL_W, COL_H, tr(T_TOOLS), BUTTON_GREEN) && !b) {
        status[0] = 0;
        page = PAGE_TOOLS;
    }
    if (ui_button(COL_X, COL_Y + 4 * COL_STEP, COL_W, COL_H, tr(T_SET_PATCHES), BUTTON_GREEN) && !b) {
        status[0] = 0;
        page = PAGE_PATCHES;
    }
    if ((ui_button(COL_X, COL_QUIT, COL_W, COL_H, tr(T_QUIT), BUTTON_RED) || ui_key(SDLK_ESCAPE)) && !b)
        *quit = true;
    /* on a phone the news goes over the picture, below its title, which
     * reaches down to about 95 design pixels */
    float sx = L.phone ? L.panel + 24 : COL_X;
    float sy = L.phone ? 112 : COL_Y + 5 * COL_STEP + 16;
    float sw = L.phone ? L.w - L.panel - 48 : 330;
    if (update_state() == UPD_AVAILABLE) {
        char line[200];
        snprintf(line, sizeof line, tr(T_UPDATE_AVAILABLE), update_version());
        ui_gold(FONT_BODY, sx, sy, line);
        if (ui_button(sx, sy + 30, SDL_min(COL_W, sw), COL_H, tr(T_UPDATE_BUTTON), BUTTON_GREEN) && !b) {
            status[0] = 0;
            update_start();
#ifdef __ANDROID__
            /* the browser downloads it; there is no progress to show */
            if (update_state() == UPD_AVAILABLE)
                say("%s", tr(T_UPDATE_BROWSER));
            else
                show_error(tr(T_UPDATE_FAILED), update_error());
#else
            page = PAGE_UPDATE;
#endif
        }
        sy += 30 + COL_H + 14;
    }
    show_status(sx, sy, sw);
    bottom_lines();
    /* bottom right, across from the version lines; on a phone above their
     * row, which reaches far into the picture */
    const char *more = tr(T_PROJECTS_BUTTON);
    float mw = SDL_max(COL_W, ui_text_width(FONT_BUTTON, more) + 40);
    float mx = (L.phone ? L.w - 24 : UI_W - COL_X) - mw;
    float my = L.phone ? L.h - 46 - 10 - COL_H : 448 * UI_GAME;
    if (ui_button(mx, my, mw, COL_H, more, BUTTON_GREEN) && !b)
        projects_open = true;
    /* this project's own page above it, and its Discord server above that */
    if (ui_button(mx, my - COL_H - 8, mw, COL_H, "GitHub", BUTTON_GREEN) && !b && !SDL_OpenURL(PROJECT_URL))
        WARN("cannot open %s: %s", PROJECT_URL, SDL_GetError());
    if (ui_button(mx, my - 2 * (COL_H + 8), mw, COL_H, tr(T_DISCORD), BUTTON_GREEN) && !b && !SDL_OpenURL(DISCORD_URL))
        WARN("cannot open %s: %s", DISCORD_URL, SDL_GetError());
}

/* The pages below, as the game's options page: its picture, the title on
 * top, a column of buttons in the middle and the red Zurück at the foot.
 * A phone has two columns below the text and Back in the top left
 * corner, where its apps have it. */
#define SUB_X 240.f
#define SUB_W 320.f
#define SUB_Y 222.f
#define SUB_STEP (30 * UI_GAME)

static struct {
    int row;                    /* buttons drawn so far on this page */
    float top;                  /* where the phone's buttons start */
    float y0;                   /* where a computer's start: SUB_Y, or higher for more */
} sub;

static float sub_page(Text title, const char *text)
{
    set_backdrop(&pic_options);
    const char *t = tr(title);
    float w = L.phone ? L.w : UI_W;
    ui_gold(FONT_PAGE, (w - ui_text_width(FONT_PAGE, t)) / 2, L.phone ? 18 : 24, t);
    sub.row = 0;
    sub.y0 = SUB_Y;
    float x = L.phone ? 40 : 130, y = L.phone ? 76 : 92;
    sub.top = y + ui_paragraph(FONT_BODY, x, y, w - 2 * x, UI_TEXT, text) + 14;
    return sub.top - 14;
}

static SDL_FRect sub_place(int i)
{
    if (!L.phone)
        return (SDL_FRect){SUB_X, sub.y0 + i * SUB_STEP, SUB_W, COL_H};
    float w = SDL_min(380.f, (L.w - 96) / 2);
    float x = (L.w - 2 * w - 16) / 2 + (i % 2) * (w + 16);
    return (SDL_FRect){x, sub.top + (i / 2) * (L.btn + 8), w, L.btn};
}

/* below the last button */
static float sub_end(void)
{
    if (!L.phone)
        return sub.y0 + sub.row * SUB_STEP;
    return sub.top + (sub.row + 1) / 2 * (L.btn + 8);
}

static bool sub_button(const char *label)
{
    SDL_FRect r = sub_place(sub.row++);
    return ui_button(r.x, r.y, r.w, r.h, label, BUTTON_GREEN) && !busy();
}

static void back_button(Page to)
{
    bool hit = L.phone ? ui_button(24, 14, 160, L.btn, tr(T_BACK), BUTTON_RED)
                       : ui_button(275, 440 * UI_GAME, 250, COL_H, tr(T_BACK), BUTTON_RED);
    if ((hit || ui_key(SDLK_ESCAPE)) && !busy()) {
        status[0] = 0;
        page = to;
    }
}

/* where the status line goes, below the buttons */
static float sub_status_y(void)
{
    return L.phone ? sub_end() : SDL_max(sub.y0 + 7 * SUB_STEP, sub_end()) + 4;
}

/* note: a hint in the place of the status line while there is none */
static void sub_back(const char *note)
{
    float x = L.phone ? 40 : 130, w = L.phone ? L.w - 80 : UI_W - 260;
    float y = sub_status_y();
    if (status[0])
        show_status(x, y, w);
    else if (note)
        ui_paragraph(FONT_BODY, x, y, w, UI_TEXT, note);
    back_button(PAGE_MAIN);
}

static void page_maps(void)
{
    char counts[160];
    snprintf(counts, sizeof counts, tr(T_MAPS_COUNT), own_count, ds_count);
    float y = sub_page(T_MAPS, tr(T_MAPS_TEXT));
    ui_gold(FONT_BODY, L.phone ? 40 : 130, y + 8, counts);
    if (L.phone)
        sub.top = y + 8 + ui_line_height(FONT_BODY) + 14;
    if (sub_button(tr(T_DS_IMPORT)))
        open_dialog(JOB_DS);
    if (sub_button(tr(T_MAP_IMPORT)))
        open_dialog(JOB_MAP);
#ifndef __ANDROID__
    /* Android shows no file manager for an app's own folders */
    if (sub_button(tr(T_MAPS_OPEN))) {
        char worlds[1300];
        worlds_dir(worlds, sizeof worlds);
        open_path(worlds);
    }
#endif
    if (work.thread) {
        SDL_FRect r = sub_place(0);
        ui_progress(r.x, sub_end() + 6, L.phone ? L.w - 2 * r.x : SUB_W, 14, -1);
    }
    sub_back(NULL);
}

/* "SoundFont: NAME", the name cut to fit room design pixels */
static void soundfont_label(char *label, size_t size, float room)
{
    char name[256];
    snprintf(name, sizeof name, "%s", soundfont[0] ? soundfont : tr(T_SOUNDFONT_NONE));
    snprintf(label, size, tr(T_SET_SOUNDFONT), name);
    size_t n = strlen(name);
    while (n > 1 && ui_text_width(FONT_BUTTON, label) > room) {
        do
            n--;
        while (n > 1 && ((unsigned char)name[n] & 0xC0) == 0x80);
        snprintf(name + n, sizeof name - n, "…");
        snprintf(label, size, tr(T_SET_SOUNDFONT), name);
    }
}

static void page_settings(void)
{
    sub_page(T_SETTINGS, tr(T_SETTINGS_TEXT));
    /* eight buttons on a computer: one row higher leaves two lines for a
     * message above Back */
    sub.y0 = SUB_Y - SUB_STEP;
    char label[160];
#ifndef __ANDROID__
    /* an Android app is always on the whole screen */
    int fullscreen = settings_get("fullscreen", 0);
    snprintf(label, sizeof label, tr(T_SET_FULLSCREEN), tr(fullscreen ? T_ON : T_OFF));
    if (sub_button(label))
        settings_set("fullscreen", !fullscreen);
#endif
    int smooth = settings_get("smooth", 0);
    snprintf(label, sizeof label, tr(T_SET_SCALING), tr(smooth ? T_SMOOTH : T_SHARP));
    if (sub_button(label))
        settings_set("smooth", !smooth);
    /* in the order Auto, FM, GM, Settlers DS (once imported), Off */
    static const Text music[] = {T_MUSIC_AUTO, T_MUSIC_FM, T_MUSIC_GM, T_OFF, T_MUSIC_DS};
    static const int next_with_ds[] = {MUSIC_FM, MUSIC_GM, MUSIC_DS, MUSIC_AUTO, MUSIC_OFF};
    bool ds_music = dsmusic_imported();
    int m = settings_get("music", MUSIC_AUTO);
    if (m < MUSIC_AUTO || m > MUSIC_DS)
        m = MUSIC_AUTO;
    snprintf(label, sizeof label, tr(T_SET_MUSIC), tr(music[m]));
    if (sub_button(label))
        settings_set("music", ds_music ? next_with_ds[m] : (m + 1) % 4);
    soundfont_label(label, sizeof label, sub_place(sub.row).w - 24);
    if (sub_button(label))
        soundfont_open = true;
    if (sub_button(language_label()))
        language_open = true;
    int fps = settings_get("show_fps", 0);
    snprintf(label, sizeof label, tr(T_SET_FPS), tr(fps ? T_ON : T_OFF));
    if (sub_button(label))
        settings_set("show_fps", !fps);
    static const Text logs[] = {T_LOG_NORMAL, T_LOG_DEBUG, T_LOG_TRACE};
    int log = settings_get(SET_LOG, 0);
    if (log < 0 || log > 2)
        log = 0;
    snprintf(label, sizeof label, tr(T_SET_LOG), tr(logs[log]));
    if (sub_button(label))
        settings_set(SET_LOG, (log + 1) % 3);
    static const Text channels[] = {T_OFF, T_UPD_STABLE, T_UPD_NIGHTLY};
    int ch = settings_get(SET_UPDATES, UPDATE_DEFAULT);
    if (ch < UPDATE_OFF || ch > UPDATE_NIGHTLY)
        ch = UPDATE_DEFAULT;
    snprintf(label, sizeof label, tr(T_SET_UPDATES), tr(channels[ch]));
    if (!update_managed() && sub_button(label)) {
        /* stable, nightly, off; another channel may offer another version */
        ch = ch == UPDATE_STABLE ? UPDATE_NIGHTLY : ch == UPDATE_NIGHTLY ? UPDATE_OFF : UPDATE_STABLE;
        settings_set(SET_UPDATES, ch);
        if (update_possible())
            update_check(ch, app_dir);
    }
    bool getting = work.thread && work.job == JOB_SOUNDFONT_GET;
    if (getting) {
        float f = soundfont_progress(data_dir);
        say(tr(T_SF_LOADING), (int)(f * GUGS_SIZE / 1048576), (GUGS_SIZE + 524288) / 1048576);
        float x = L.phone ? 40 : 130, w = L.phone ? L.w - 80 : UI_W - 260;
        ui_progress(x, sub_status_y() + ui_line_height(FONT_BODY) + 6, w, 14, f);
    }
    sub_back(soundfont[0] || getting ? NULL : tr(T_SOUNDFONT_HINT));
}

/* The list of runtime/patchlist.h, as on the game's Patches page: a heading
 * per group, a tick per switch, a button per value, sub-patches indented
 * and grey while their parent is off. A phone puts each group in a column
 * of its own. */
static void page_patches(void)
{
    float top = sub_page(T_SET_PATCHES, tr(T_PATCHES_TEXT)) + 14;
    const float indent = 30, row = L.phone ? 44 : 32, head = L.phone ? 34 : row;
    /* the list scrolls in the room between the text and Back (on a phone
     * Back is in the corner above, so the room goes down to the foot) */
    static UiScroll scroll;
    float area_x = L.phone ? 24 : 120, area_w = L.phone ? L.w - 48 : 570;
    float area_y = top - 6, area_h = (L.phone ? L.h - 8 : 440 * UI_GAME - 12) - area_y;
    /* a phone has two columns: comfort left, the game patches and the
     * fixes right, one below the other */
    float content = 0, column[2] = {0, 0};
    for (int g = PATCH_COMFORT; g <= PATCH_CHEAT; g++) {
        int n = 0;
        for (int id = 0; id < P_COUNT; id++)
            n += patch_defs[id].group == (PatchGroup)g && PATCH_ON_THIS_DEVICE(id);
        float h = head + n * row + 8;
        column[g != PATCH_COMFORT] += h;
        content += h;
    }
    if (L.phone)
        content = SDL_max(column[0], column[1]);
    ui_scroll_begin(&scroll, area_x, area_y, area_w, area_h, content + 12);
    float col_w = L.phone ? (L.w - 96 - 26) / 2 : 520;
    top -= scroll.offset;
    float y = top;
    static const Text group_titles[] = {[PATCH_COMFORT] = T_GROUP_COMFORT, [PATCH_GAME] = T_GROUP_GAME,
                                        [PATCH_FIX] = T_GROUP_FIX, [PATCH_CHEAT] = T_GROUP_CHEAT};
    for (int g = PATCH_COMFORT; g <= PATCH_CHEAT; g++) {
        float x = L.phone ? 40 + (g != PATCH_COMFORT) * (col_w + 16) : 130;
        if (L.phone && g <= PATCH_GAME)
            y = top;
        ui_gold(FONT_BODY, x, y, tr(group_titles[g]));
        y += head;
        for (int id = 0; id < P_COUNT; id++) {
            const PatchDef *d = &patch_defs[id];
            if (d->group != (PatchGroup)g || !PATCH_ON_THIS_DEVICE(id))
                continue;
            bool sub_entry = d->parent != PATCH_NO_PARENT;
            float ex = x + (sub_entry ? indent : 0), ew = col_w - (sub_entry ? indent : 0);
            ui_disabled(sub_entry && !patch_on((PatchId)d->parent));
            if (d->count) {
                char label[120];
                patch_value_label(id, label, sizeof label);
                float bh = L.phone ? L.btn - 8 : 28;
                if (ui_button(ex, y - (bh - 20) / 2, SDL_min(ew, 340.f), bh, label, BUTTON_GREEN) && !busy()) {
                    int i = 0;
                    while (i < d->count && d->values[i] != patch_get((PatchId)id))
                        i++;
                    settings_set(d->key, d->values[(i + 1) % d->count]);
                }
            } else {
                bool on = patch_get((PatchId)id) != 0;
                if (ui_checkbox(ex, y, ew, tr(patch_name(id)), &on) && !busy()) {
                    /* a game patch also changes saved games: ask first */
                    if (on && patch_asks((PatchId)id)) {
                        modal.open = true;
                        modal.confirm = id;
                        modal.notice = false;
                        snprintf(modal.text, sizeof modal.text, "%s", tr(T_RISK_TEXT));
                        modal.detail[0] = 0;
                    } else {
                        settings_set(d->key, on);
                    }
                }
            }
            ui_disabled(false);
            y += row;
        }
        y += 8;
    }
    ui_scroll_end();
    back_button(PAGE_MAIN);
}

static void check_copy(void)
{
    char name[256], missing[400] = "S2.EXE";
    if (module_installed(name, sizeof name) && module_complete(game_path, missing, sizeof missing))
        say(tr(T_CHECK_OK), edition());
    else
        show_error(tr(T_CHECK_BAD), missing);
}

static void page_tools(void)
{
#ifdef __ANDROID__
    /* no file manager opens a folder here, so the page names it */
    char text[1600], at[1300], dir[1000];
    folder_name(dir, sizeof dir, data_dir);
    if (in_app(dir))
        snprintf(at, sizeof at, "%s", tr(T_DATA_IN_APP));
    else
        snprintf(at, sizeof at, tr(T_DATA_AT), dir);
    snprintf(text, sizeof text, "%s %s", tr(T_TOOLS_TEXT), at);
    sub_page(T_TOOLS, text);
    if (sub_button(tr(T_DATA_CHANGE)))
        open_data_page();
#else
    sub_page(T_TOOLS, tr(T_TOOLS_TEXT));
#endif
    if (sub_button(tr(T_CHANGE_FOLDER)))
        open_dialog(JOB_INSTALL);
    if (sub_button(tr(T_RETRANSLATE)))
        translate(false, PAGE_TOOLS);
    if (sub_button(tr(T_CHECK)))
        check_copy();
#ifndef __ANDROID__
    char path[1400];
    if (sub_button(tr(T_OPEN_SAVES))) {
        saves_dir(path, sizeof path);
        open_path(path);
    }
    if (sub_button(tr(T_OPEN_DATA)))
        open_path(data_dir);
    if (sub_button(tr(T_OPEN_LOG)))
        open_path(rt_log_path());
#endif
    if (!update_managed() && sub_button(tr(T_CHECK_UPDATES))) {
        if (update_possible()) {
            int ch = settings_get(SET_UPDATES, UPDATE_DEFAULT);
            update_check(ch == UPDATE_OFF ? UPDATE_STABLE : ch, app_dir);
            update_asked = true;
            status[0] = 0;
        } else {
            say("%s", tr(T_UPDATE_SELF_BUILT));
        }
    }
    sub_back(NULL);
}

/* the window that wants an OK, above whatever page is shown */
static void draw_modal(void)
{
    ui_dim();
    ui_block(false);
    float pw = L.phone ? L.w : UI_W, ph = L.phone ? L.h : UI_H;
    float x = L.phone ? 60 : 130, w = pw - 2 * x, bh = L.phone ? L.btn : 34;
    float h = 116 + bh + ui_paragraph_height(FONT_BODY, w - 60, modal.text) +
              (modal.detail[0] ? ui_paragraph_height(FONT_SMALL, w - 60, modal.detail) + 10 : 0);
    if (h > ph - (L.phone ? 24 : 80))
        h = ph - (L.phone ? 24 : 80);
    float y0 = (ph - h) / 2;
    bool confirm = modal.confirm >= 0;
    float y = ui_frame(x, y0, w, h, tr(confirm ? T_RISK_TITLE : modal.notice ? T_DOWNGRADE_TITLE : T_ERROR));
    y += 6 + ui_paragraph(FONT_BODY, x + 30, y, w - 60, confirm || modal.notice ? UI_TEXT : UI_ERROR, modal.text);
    if (modal.detail[0])
        ui_paragraph(FONT_SMALL, x + 30, y + 4, w - 60, UI_TEXT, modal.detail);
    float by = y0 + h - 30 - bh;
    if (confirm) {
        if (ui_button(x + 30, by, 200, bh, tr(T_RISK_CANCEL), BUTTON_RED) || ui_key(SDLK_ESCAPE)) {
            modal.open = false;
            modal.confirm = -1;
        } else if (ui_button(x + w - 30 - 200, by, 200, bh, tr(T_RISK_CONFIRM), BUTTON_GREEN) ||
                   ui_key(SDLK_RETURN)) {
            settings_set(patch_defs[modal.confirm].key, 1);
            modal.open = false;
            modal.confirm = -1;
        }
        return;
    }
#ifndef __ANDROID__
    if (!modal.notice && ui_button(x + 30, by, 200, bh, tr(T_OPEN_LOG), BUTTON_GREEN))
        open_path(rt_log_path());
#endif
    if (ui_button(x + w - 30 - 140, by, 140, bh, tr(T_OK), BUTTON_GREEN) ||
        ui_key(SDLK_RETURN) || ui_key(SDLK_ESCAPE))
        modal.open = false;
}

/* the start once the data folder is settled; on Android after its page */
static void launcher_ready(void)
{
    check_downgrade();
    first_start = !module_installed(config, sizeof config);
    page = first_start ? PAGE_WELCOME : PAGE_MAIN;
    if (!first_start) {
        load_pictures();
        count_maps();
    }
    INFO("launcher: data folder %s, %s", data_dir, first_start ? "no game yet" : config);
    if (update_possible() && (!opt_script || SDL_getenv("S2R_UPDATE_URL")))
        update_check(settings_get(SET_UPDATES, UPDATE_DEFAULT), app_dir);
}

#ifndef __ANDROID__
/* --play: from the start of the game to its end, 1 after an error. The
 * window opens for a translation that is due, which goes on into the game,
 * and for an error, which ends here with its OK. */
static int play_straight(void)
{
    straight = true;
    page = PAGE_MAIN;
    play();
    bool failed = false, shown = false, closed = false, again = false;
    while (!closed && (child.proc || work.thread || modal.open)) {
        SDL_Event e;
        if (child.proc) {
            shown = false;
            SDL_Delay(50);
            while (ui_window() && SDL_PollEvent(&e)) {
            }
            poll_game();
            continue;
        }
        if (!shown) {
            show_window();
            shown = true;
        }
        if (SDL_WaitEventTimeout(&e, again ? 0 : 16)) {
            do {
                if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED)
                    closed = true;
                ui_event(&e);
            } while (SDL_PollEvent(&e));
        }
        poll_work();
        failed = failed || modal.open;
        if (child.proc)
            continue;
        ui_begin();
        layout();
        ui_block(modal.open);
        if (page == PAGE_TRANSLATE)
            page_translate();
        else
            page_main(&closed);
        if (modal.open)
            draw_modal();
        again = ui_end();
    }
    if (ui_window())
        ui_close();
    return failed;
}
#endif

int launcher_run(int argc, char **argv)
{
    saved_argc = argc;
    saved_argv = argv;
    const char *dir = user_dir();
    if (!dir)
        fatal("ReSettlered II has no data folder: give --user-dir DIR");
    snprintf(data_dir, sizeof data_dir, "%s", dir);
    snprintf(app_dir, sizeof app_dir, "%s", user_app_dir());
    snprintf(game_path, sizeof game_path, "%s", module_installed_dir());
    snprintf(gen_path, sizeof gen_path, "%sgen", app_dir);
    snprintf(ds_path, sizeof ds_path, "%sdsmaps", data_dir);
    settings_load();
    language_load();
    dialog.lock = SDL_CreateMutex();
#ifndef __ANDROID__
    if (opt_play && module_installed(config, sizeof config)) {
        INFO("launcher: data folder %s, %s, playing at once", data_dir, config);
        return play_straight();
    }
#endif
    show_window();
    if (opt_script)
        load_script(opt_script);
#ifdef __ANDROID__
    open_data_page();
    if (!data_folder.ready)
        INFO("launcher: no data folder chosen yet, the data is in %s", data_dir);
    else
#endif
        launcher_ready();

    bool quit = false, again = false;
    while (!quit && !play_here) {
        UpdateState us = update_state();
        bool moving = work.thread || page == PAGE_COPY || page == PAGE_TRANSLATE || opt_script ||
                      us == UPD_CHECKING || us == UPD_DOWNLOADING || us == UPD_INSTALLING;
#ifdef __ANDROID__
        moving = moving || data_folder.thread || data_folder.waiting;
#endif
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, child.proc ? 100 : again ? 0 : moving ? 16 : 500)) {
            do {
                if ((e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) && !child.proc)
                    quit = true;
                ui_event(&e);
            } while (SDL_PollEvent(&e));
        }
        if (opt_script && !run_script())
            quit = true;
        poll_dialog();
#ifdef __ANDROID__
        poll_data();
#endif
        poll_work();
        poll_game();
        poll_update(&quit);
        if (child.proc)
            continue;           /* hidden while the game runs */
        ui_begin();
        layout();
#ifdef __ANDROID__
        if (android_upright()) {
            hud_turn_hint();
            again = ui_end();
            continue;
        }
#endif
        if (page <= PAGE_DS || (page == PAGE_TRANSLATE && first_start))
            set_backdrop(NULL);
        ui_block(modal.open || language_open || soundfont_open || projects_open);
        switch (page) {
#ifdef __ANDROID__
        case PAGE_DATA: page_data(&quit); break;
#endif
        case PAGE_WELCOME: page_welcome(&quit); break;
        case PAGE_COPY: page_copy(); break;
        case PAGE_DS: page_ds(); break;
        case PAGE_TRANSLATE: page_translate(); break;
        case PAGE_MAIN: page_main(&quit); break;
        case PAGE_MAPS: page_maps(); break;
        case PAGE_SETTINGS: page_settings(); break;
        case PAGE_PATCHES: page_patches(); break;
        case PAGE_TOOLS: page_tools(); break;
        case PAGE_UPDATE: page_update(); break;
        }
        if (language_open && !modal.open)
            draw_languages();
        if (soundfont_open && !modal.open)
            draw_soundfont_window();
        if (projects_open && !modal.open)
            draw_projects();
        if (modal.open)
            draw_modal();
        again = ui_end();
    }
    /* only a test script quits while the game runs */
    if (child.proc)
        SDL_KillProcess(child.proc, false);
    ui_close();
    if (play_here) {
        game_dir = game_path;
        return -1;
    }
    return 0;
}

const char *launcher_gen_dir(void)
{
    return play_here ? gen_path : NULL;
}
