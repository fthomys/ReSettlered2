/* The player's data folder.
 *
 * DOS games write into their own directory: saved games, the chosen
 * resolution and campaign progress in SAVE\, and some files they rebuild
 * at every start. A game directory then changes with every session, and
 * one that is read-only (a package, a shared install) cannot be played.
 * Here everything the game writes goes to the player's data folder, the
 * one SDL names for the platform (~/.local/share/ReSettlered2 on Linux,
 * Application Support on macOS, AppData on Windows), in a folder per game
 * version, since saved games of one build may not suit another. The config
 * says what that is (game->save_dir, game->user_files); the game
 * directory is then only read. A folder "portable" beside the program
 * takes the data folder's place, and so does the one RecompLauncher names
 * (docs/launcher.md, RecompLauncher). On Android it is a folder in shared
 * storage the player chooses (docs/android.md, Data folder), and the copy
 * of the game with its translation stays in the app's own storage.
 *
 * A save directory that is new or empty is filled from the game's own, so
 * existing saved games and the campaign progress come along; GOG's
 * installer keeps that folder elsewhere, hence a list of places. The
 * game directory keeps its copy. Empty counts as new because the
 * launcher's button for the saved games creates the folder, and a player
 * may press it before the game ever started: the game then found no
 * MISSION.DAT and stopped at every start. */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "module.h"
#include "rt.h"

const char *opt_user_dir;

/* A folder and not a marker file: Explorer hides extensions, and a new
 * "portable.txt" easily ends up as portable.txt.txt. */
#define PORTABLE_DIR "portable"

/* The folder RecompLauncher keeps, backs up and removes with the game. It
 * goes before portable/, which an update of the program could reach. */
static const char *launcher_dir(void)
{
    const char *dir = SDL_getenv("RECOMPLAUNCHER_DATA");
    return dir && dir[0] ? dir : NULL;
}

bool user_portable(void)
{
    static int found = -1;
    if (opt_user_dir || launcher_dir())
        return false;
    if (found < 0) {
        char path[1024];
        SDL_PathInfo info;
        snprintf(path, sizeof path, "%s" PORTABLE_DIR, platform_base_dir());
        found = SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY;
    }
    return found;
}

bool user_contained(void)
{
    return !opt_user_dir && (launcher_dir() || user_portable());
}

/* Before the project took the II, the data folder was "ReSettlered" next
 * to this one. SDL has just created the new folder; while it is still
 * empty, the old one takes its place, with the copy of the game, the
 * saved games and the settings. */
static SDL_EnumerationResult SDLCALL found_entry(void *data, const char *dir, const char *name)
{
    (void)dir;
    (void)name;
    *(bool *)data = true;
    return SDL_ENUM_SUCCESS;    /* one is enough */
}

#ifndef __ANDROID__
static void move_old_folder(const char *base)
{
    char now[1024], old[1024];
    snprintf(now, sizeof now, "%s", base);
    size_t n = strlen(now);
    while (n && (now[n - 1] == '/' || now[n - 1] == '\\'))
        now[--n] = 0;
    size_t cut = n;
    while (cut && now[cut - 1] != '/' && now[cut - 1] != '\\')
        cut--;
    snprintf(old, sizeof old, "%.*sReSettlered", (int)cut, now);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(old, &info) || info.type != SDL_PATHTYPE_DIRECTORY)
        return;
    bool used = false;
    SDL_EnumerateDirectory(now, found_entry, &used);
    if (used)
        return;
    if (!SDL_RemovePath(now) || !SDL_RenamePath(old, now)) {
        WARN("cannot move the old data folder %s to %s: %s", old, now, SDL_GetError());
        SDL_CreateDirectory(now);
        return;
    }
    INFO("moved the data folder %s to %s", old, now);
}
#endif

/* user_dir(); user_dir_set changes it on Android */
static char user_base[1024];

const char *user_dir(void)
{
    if (user_base[0])
        return user_base;
    if (opt_user_dir) {
        snprintf(user_base, sizeof user_base, "%s/", opt_user_dir);
    } else if (launcher_dir()) {
        snprintf(user_base, sizeof user_base, "%s/", launcher_dir());
    } else if (opt_headless) {
        return NULL;
    } else if (user_portable()) {
        snprintf(user_base, sizeof user_base, "%s" PORTABLE_DIR "/", platform_base_dir());
    } else {
#ifdef __ANDROID__
        /* until the launcher has the player choose, the app's storage */
        char chosen[1000];
        if (android_data_folder(chosen, sizeof chosen))
            snprintf(user_base, sizeof user_base, "%s/", chosen);
        else
            snprintf(user_base, sizeof user_base, "%s", platform_base_dir());
#else
        char *pref = SDL_GetPrefPath("", RT_DIR_NAME);
        if (!pref)
            return NULL;
        snprintf(user_base, sizeof user_base, "%s", pref);
        SDL_free(pref);
        move_old_folder(user_base);
#endif
    }
    if (!SDL_CreateDirectory(user_base)) {
        WARN("cannot create %s: %s", user_base, SDL_GetError());
        user_base[0] = 0;
        return NULL;
    }
    return user_base;
}

const char *user_app_dir(void)
{
#ifdef __ANDROID__
    return platform_base_dir();
#else
    return user_dir();
#endif
}

#ifdef __ANDROID__
void user_dir_set(const char *dir)
{
    size_t n = strlen(dir);
    while (n && dir[n - 1] == '/')
        n--;
    snprintf(user_base, sizeof user_base, "%.*s/", (int)n, dir);
}
#endif

typedef struct {
    const char *to;
    int files;
} Copy;

static SDL_EnumerationResult copy_one(void *data, const char *dir, const char *name)
{
    Copy *c = data;
    char from[1024], to[1024];
    snprintf(from, sizeof from, "%s%s", dir, name);
    snprintf(to, sizeof to, "%s/%s", c->to, name);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(from, &info) && info.type == SDL_PATHTYPE_FILE) {
        if (SDL_CopyFile(from, to))
            c->files++;
        else
            WARN("cannot copy %s to %s: %s", from, to, SDL_GetError());
    }
    return SDL_ENUM_CONTINUE;
}

/* A new save directory gets the files of the first place that exists */
static void fill_save_dir(const char *save)
{
    for (const char *const *p = game->save_from; *p; p++) {
        char from[1024];
        SDL_PathInfo info;
        if (!dos_to_host(*p, from, sizeof from, true) || !SDL_GetPathInfo(from, &info)
            || info.type != SDL_PATHTYPE_DIRECTORY)
            continue;
        Copy c = {save, 0};
        SDL_EnumerateDirectory(from, copy_one, &c);
        INFO("filled %s with %d files from %s", save, c.files, from);
        return;
    }
    WARN("no save directory in the game directory to fill %s from", save);
}

/* Not every copy has a save directory to fill from: Heroic keeps GOG's in
 * its own config folder, not in the game's. The files the game cannot
 * start without are then written with their initial content (config
 * "save_defaults"). */
static void write_save_defaults(void)
{
    for (const char *const *p = game->save_defaults; p && p[0] && p[1]; p += 2) {
        char dos[256], host[1536];
        snprintf(dos, sizeof dos, "%s\\%s", game->save_dir, p[0]);
        if (dos_to_host(dos, host, sizeof host, true))
            continue;
        if (dos_to_host(dos, host, sizeof host, false) && SDL_SaveFile(host, p[1], strlen(p[1])))
            INFO("wrote %s with its initial content", host);
        else
            WARN("cannot write %s: %s", dos, SDL_GetError());
    }
}

void user_data_init(void)
{
    if (!game->user_dir[0])
        return;
    const char *base = user_dir();
    if (!base) {
        INFO("headless without --user-dir: the game writes into its own directory");
        return;
    }
    char dir[1024];
    snprintf(dir, sizeof dir, "%s%s", base, game->user_dir);
    if (!SDL_CreateDirectory(dir)) {
        WARN("cannot create %s: %s; the game writes into its own directory", dir, SDL_GetError());
        return;
    }
    if (game->save_dir[0]) {
        char save[1536];
        snprintf(save, sizeof save, "%s/%s", dir, game->save_dir);
        SDL_PathInfo info;
        if (!SDL_GetPathInfo(save, &info) && !SDL_CreateDirectory(save)) {
            WARN("cannot create %s: %s", save, SDL_GetError());
            return;
        }
        bool used = false;
        SDL_EnumerateDirectory(save, found_entry, &used);
        if (!used)
            fill_save_dir(save);
        dos_mount(game->save_dir, save);
        write_save_defaults();
    }
    for (const char *const *f = game->user_files; *f; f++) {
        const char *name = strrchr(*f, '\\');
        name = name ? name + 1 : *f;
        char host[1536];
        snprintf(host, sizeof host, "%s/%s", dir, name);
        dos_mount(*f, host);
    }
}
