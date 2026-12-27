/* The setup step RecompLauncher runs before the first Play and after every
 * new release (--prepare, docs/launcher.md, "RecompLauncher"): the
 * launcher's first start without its window.
 *
 * RecompLauncher reads what this prints. "progress <0 to 1> <text>" moves its
 * bar, "wrong-input <input> <reason>" sends the player back to that file,
 * and after a failure it shows the last lines, so the reason comes last. The
 * inputs are named in recomplauncher.json. It can end this process at any
 * point; the next run then does what is not done yet. */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "launcher.h"
#include "module.h"
#include "rt.h"

static const char *data_dir;

static void report(float fraction, const char *text)
{
    printf("progress %.2f %s\n", fraction, text);
    fflush(stdout);
}

/* The long steps count on their own; a thread passes that on while the step
 * holds the main one. */
static struct {
    float from, to;             /* the step's part of the bar */
    float (*measure)(char *text, size_t n);
    Progress progress;
    SDL_AtomicInt stop;
    SDL_Thread *thread;
} meter;

static float counted(void)
{
    int total = SDL_GetAtomicInt(&meter.progress.total), done = SDL_GetAtomicInt(&meter.progress.done);
    return total > 0 ? SDL_min(1.f, (float)done / (float)total) : 0;
}

static float copying(char *text, size_t n)
{
    snprintf(text, n, "%s", tr(T_COPY_TITLE));
    return counted();
}

static float compiling(char *text, size_t n)
{
    int total = SDL_GetAtomicInt(&meter.progress.total);
    if (total > 0)
        snprintf(text, n, tr(T_GCC_TEXT), SDL_GetAtomicInt(&meter.progress.done), total);
    else
        snprintf(text, n, "%s", tr(T_GCC_TITLE));
    return counted();
}

static float downloading(char *text, size_t n)
{
    float f = soundfont_progress(data_dir);
    snprintf(text, n, tr(T_SF_LOADING), (int)(f * GUGS_SIZE / 1048576), (GUGS_SIZE + 524288) / 1048576);
    return f;
}

static int SDLCALL watch(void *data)
{
    (void)data;
    char text[400], last[400] = "";
    do {
        float f = meter.from + (meter.to - meter.from) * meter.measure(text, sizeof text);
        char line[420];
        snprintf(line, sizeof line, "%.2f %.390s", f, text);
        if (strcmp(line, last)) {
            report(f, text);
            snprintf(last, sizeof last, "%.399s", line);
        }
        SDL_Delay(100);
    } while (!SDL_GetAtomicInt(&meter.stop));
    return 0;
}

static void start_meter(float from, float to, float (*measure)(char *text, size_t n))
{
    meter.from = from;
    meter.to = to;
    meter.measure = measure;
    SDL_SetAtomicInt(&meter.progress.done, 0);
    SDL_SetAtomicInt(&meter.progress.total, 0);
    SDL_SetAtomicInt(&meter.stop, 0);
    meter.thread = SDL_CreateThread(watch, "setup progress", NULL);
}

static void stop_meter(void)
{
    SDL_SetAtomicInt(&meter.stop, 1);
    SDL_WaitThread(meter.thread, NULL);
    meter.thread = NULL;
}

/* input: the file at fault, or NULL when choosing another would not help */
static int fail(const char *input, Text text, const char *detail)
{
    INFO("setup: %s %s", tr(text), detail);
    if (input)
        printf("wrong-input %s %s\n", input, tr(text));
    else
        printf("%s %s\n", tr(text), detail);
    fflush(stdout);
    return 1;
}

static int fail_reason(const char *input, int reason, const char *detail)
{
    bool files_fault = reason != LAUNCH_COPY_FAILED && reason != LAUNCH_NOT_SAVED;
    return fail(files_fault ? input : NULL, launcher_reason(reason), detail);
}

/* the 31 MB come once, not with every release */
static bool have_generaluser(void)
{
    char path[1300];
    SDL_PathInfo info;
    snprintf(path, sizeof path, "%s" USER_SOUNDFONTS "/" GUGS_FILE, data_dir);
    return SDL_GetPathInfo(path, &info) && info.size == GUGS_SIZE;
}

int launcher_prepare(const char *game, const char *ds, const char *soundfont, bool get_soundfont)
{
    data_dir = user_dir();
    if (!data_dir)
        fatal("--prepare needs a data folder: RECOMPLAUNCHER_DATA or --user-dir DIR");
    settings_load();
    language_load();

    char err[4400] = "", name[256], config[256], path[1200], gen[1200];
    const char *copy = module_installed_dir();
    snprintf(gen, sizeof gen, "%sgen", user_app_dir());
    if (game) {
        start_meter(0, 0.2f, copying);
        int r = module_install(game, &meter.progress, err, sizeof err);
        stop_meter();
        if (r)
            return fail_reason("game", r, err);
    } else if (!module_installed(config, sizeof config)) {
        return fail("game", T_NO_EXE, copy);
    }
    if (ds) {
        report(0.2f, tr(T_DS_TITLE));
        snprintf(path, sizeof path, "%sdsmaps", data_dir);
        int r = dsmaps_import(ds, path, err, sizeof err);
        if (r < 0)
            return fail_reason("ds", r, err);
    }
    if (soundfont) {
        report(0.25f, tr(T_SF_TITLE));
        int r = soundfont_import(data_dir, soundfont, name, sizeof name, err, sizeof err);
        if (r < 0)
            return fail_reason("soundfont", r, err);
    } else if (get_soundfont && !have_generaluser()) {
        start_meter(0.25f, 0.4f, downloading);
        int r = soundfont_download(data_dir, name, sizeof name, err, sizeof err);
        stop_meter();
        if (r < 0)
            return fail_reason(NULL, r, err);
    }

    if (!module_translated(copy, gen)) {
        report(0.4f, tr(T_TRANSLATE_TITLE));
        if (!module_translate(copy, gen, err, sizeof err))
            return fail(NULL, T_TRANSLATE_FAILED, err);
    }
    if (module_gcc_wanted(gen)) {
        start_meter(0.5f, 0.99f, compiling);
        bool ok = module_build_gcc(gen, &meter.progress, err, sizeof err);
        stop_meter();
        /* the game then runs on TinyCC's code */
        if (!ok)
            printf("%s %s\n", tr(T_GCC_FAILED), err);
    }
    report(1, tr(T_PREPARED));
    return 0;
}
