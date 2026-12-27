/* The launcher's copy of the game (docs/launcher.md). The first start in
 * the launcher window and --install DIR check that DIR holds a supported
 * S2.EXE and copy what the game reads into game/ in the data folder, so the
 * game runs without the CD, the USB stick or the folder it came from. The
 * window plays that copy.
 *
 * Only what the game opens comes along: S2.EXE and SETUP.INI, DATA, GFX,
 * DRIVERS, SAVE, WORLDS (the map chooser's own maps) and GOG's
 * __support/save, where its installer keeps the SAVE folder. GOG's folder
 * also holds DOSBox, installer files, the intro with its own DOS player
 * and a 279 MB CD image, none of which S2.EXE opens. The Android picker
 * takes the same names (ResettleredActivity.GAME_PARTS). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "host.h"
#include "launcher.h"
#include "module.h"
#include "rt.h"

static const struct {
    const char *path;           /* '/' between levels, any case on disk */
    bool needed;
} wanted[] = {
    {"S2.EXE", true}, {"SETUP.INI", false}, {"DATA", true}, {"GFX", true},
    {"DRIVERS", true}, {"SAVE", false}, {"WORLDS", false}, {"__support/save", false},
};

/* What S2.EXE opens in every edition. Without one of them the game gives
 * up, sometimes only when a match starts. Files only some editions have
 * are left out, and so is DRIVERS, without which the game runs silently. */
static const struct {
    const char *dir, *files;
} game_files[] = {
    {"DATA", "BOOT_Y.LST BOOT_Z.LST CREDITS.LST MAP_0_Y.LST MAP_0_Z.LST MAP_1_Y.LST MAP_1_Z.LST "
             "MAP_2_Y.LST MAP_2_Z.LST MIS0BOBS.LST MIS1BOBS.LST MIS2BOBS.LST MIS3BOBS.LST "
             "MIS4BOBS.LST MIS5BOBS.LST RESOURCE.DAT RESOURCE.IDX"},
    {"DATA/ANIMDAT", "ROM_ANIM.DAT"},
    {"DATA/BOBS", "BOAT.LST CARRIER.BOB JOBS.BOB"},
    {"DATA/CBOB", "ROM_BOBS.LST"},
    {"DATA/IO", "FONT14.FNT IO.DAT IO.IDX"},
    {"DATA/MAPS", "MISS200.WLD MISS201.WLD MISS202.WLD MISS203.WLD MISS204.WLD MISS205.WLD "
                  "MISS206.WLD MISS207.WLD MISS208.WLD MISS209.WLD"},
    {"DATA/MAPS2", "AFRICA.WLD AUSTRA.WLD EUROPE.WLD GREEN.WLD JAPAN.WLD NAMERICA.WLD "
                   "NASIA.WLD SAMERICA.WLD SASIA.WLD"},
    {"DATA/MBOB", "AFR_ICON.LST AFR_Y.LST AFR_Z.LST JAP_ICON.LST JAP_Y.LST JAP_Z.LST "
                  "ROM_ICON.LST ROM_Y.LST ROM_Z.LST VIK_ICON.LST VIK_Y.LST VIK_Z.LST "
                  "WAFR_Y.LST WAFR_Z.LST WJAP_Y.LST WJAP_Z.LST WROM_Y.LST WROM_Z.LST "
                  "WVIK_Y.LST WVIK_Z.LST"},
    {"DATA/MISSIONS", "MIS_0000.RTX MIS_0001.RTX MIS_0002.RTX MIS_0003.RTX MIS_0004.RTX "
                      "MIS_0005.RTX MIS_0006.RTX MIS_0007.RTX MIS_0008.RTX MIS_0009.RTX"},
    {"DATA/SOUNDDAT", "SOUND.LST"},
    {"DATA/TEXTURES", "GOU5.DAT GOU6.DAT GOU7.DAT"},
    {"GFX/PALETTE", "PAL5.BBM PAL6.BBM PAL7.BBM"},
    {"GFX/PICS", "SETUP010.LBM SETUP013.LBM SETUP015.LBM SETUP801.LBM SETUP802.LBM SETUP803.LBM "
                 "SETUP804.LBM SETUP805.LBM SETUP806.LBM WORLD.LBM WORLDMSK.LBM"},
    {"GFX/PICS/MISSION", "AFRICA.LBM AUSTRA.LBM EUROPE.LBM GREEN.LBM JAPAN.LBM NAMERICA.LBM "
                         "NASIA.LBM SAMERICA.LBM SASIA.LBM"},
    {"GFX/TEXTURES", "TEX5.LBM TEX6.LBM TEX7.LBM"},
};

typedef struct {
    uint64_t bytes;
    unsigned files;
    bool failed;
    char err[4400];       /* a path and SDL's reason */
    Progress *progress;   /* NULL from the command line */
} Copy;

const char *module_installed_dir(void)
{
    static char dir[1100];
    const char *data = user_app_dir();
    if (!data)
        return NULL;
    snprintf(dir, sizeof dir, "%sgame", data);
    return dir;
}

/* path below base, each level found in any case; malloc'd, NULL if absent */
static char *find_path(const char *base, const char *path)
{
    char *cur = xstrdup(base);
    char part[256];
    while (*path) {
        size_t n = strcspn(path, "/");
        snprintf(part, sizeof part, "%.*s", (int)n, path);
        char *next = find_file(cur, part);
        free(cur);
        if (!next)
            return NULL;
        cur = next;
        path += n + (path[n] == '/');
    }
    return cur;
}

bool module_complete(const char *dir, char *missing, size_t missingsz)
{
    int absent = 0;
    size_t len = 0;
    missing[0] = 0;
    for (size_t i = 0; i < sizeof game_files / sizeof game_files[0]; i++) {
        char *sub = find_path(dir, game_files[i].dir);
        for (const char *s = game_files[i].files; *s; s += strspn(s, " ")) {
            char name[32];
            size_t n = strcspn(s, " ");
            snprintf(name, sizeof name, "%.*s", (int)n, s);
            s += n;
            char *file = sub ? find_file(sub, name) : NULL;
            SDL_PathInfo info;
            /* a copy that broke off can leave an empty file behind */
            if ((!file || !SDL_GetPathInfo(file, &info) || !info.size) && ++absent <= 3 && len < missingsz)
                len += (size_t)snprintf(missing + len, missingsz - len, "%s%s/%s", absent > 1 ? ", " : "",
                                        game_files[i].dir, name);
            free(file);
        }
        free(sub);
    }
    if (absent > 3 && len < missingsz)
        snprintf(missing + len, missingsz - len, " (+%d)", absent - 3);
    return !absent;
}

/* one directory being copied: SDL hands the callback a single pointer */
typedef struct {
    Copy *c;
    const char *to;
    const char *only;       /* the entry to copy, in any case; NULL for all */
} Level;

static void copy_tree(Copy *c, const char *from, const char *to);

static void copy_file(Copy *c, const char *from, const char *to, uint64_t size)
{
    if (!SDL_CopyFile(from, to)) {
        snprintf(c->err, sizeof c->err, "cannot copy %s: %s", from, SDL_GetError());
        c->failed = true;
        return;
    }
    c->bytes += size;
    c->files++;
    if (c->progress)
        SDL_SetAtomicInt(&c->progress->done, (int)(c->bytes >> 10));
}

/* the bytes below a path, for the progress bar */
static SDL_EnumerationResult measure_entry(void *data, const char *dir, const char *name)
{
    char path[2048];
    snprintf(path, sizeof path, "%s%s", dir, name);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info))
        return SDL_ENUM_CONTINUE;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(path, measure_entry, data);
    else
        *(uint64_t *)data += info.size;
    return SDL_ENUM_CONTINUE;
}

static uint64_t measure(const char *path)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(path, &info))
        return 0;
    if (info.type != SDL_PATHTYPE_DIRECTORY)
        return info.size;
    uint64_t total = 0;
    SDL_EnumerateDirectory(path, measure_entry, &total);
    return total;
}

static SDL_EnumerationResult copy_entry(void *data, const char *dir, const char *name)
{
    Level *lv = data;
    Copy *c = lv->c;
    if (lv->only && strcasecmp(name, lv->only))
        return SDL_ENUM_CONTINUE;
    char from[2048], to[2048];
    snprintf(from, sizeof from, "%s%s", dir, name);
    /* GOG's Polish edition has both DRIVERS and Drivers, two folders where
     * case counts. The game finds only one, so the copy has only one. */
    char *there = find_file(lv->to, name);
    if (there)
        snprintf(to, sizeof to, "%s", there);
    else
        snprintf(to, sizeof to, "%s/%s", lv->to, lv->only ? lv->only : name);
    free(there);
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(from, &info)) {
        snprintf(c->err, sizeof c->err, "cannot read %s: %s", from, SDL_GetError());
        c->failed = true;
        return SDL_ENUM_FAILURE;
    }
    if (info.type == SDL_PATHTYPE_DIRECTORY) {
        copy_tree(c, from, to);
    } else if (info.type == SDL_PATHTYPE_FILE) {
        copy_file(c, from, to, info.size);
    }
    return c->failed ? SDL_ENUM_FAILURE : SDL_ENUM_CONTINUE;
}

static void copy_tree(Copy *c, const char *from, const char *to)
{
    if (!SDL_CreateDirectory(to)) {
        snprintf(c->err, sizeof c->err, "cannot create %s: %s", to, SDL_GetError());
        c->failed = true;
        return;
    }
    Level lv = {c, to, NULL};
    /* An unreadable folder would otherwise leave an incomplete copy that
     * counts as done, and the old game folder gets deleted after it. */
    if (!SDL_EnumerateDirectory(from, copy_entry, &lv) && !c->failed) {
        snprintf(c->err, sizeof c->err, "cannot read %s: %s", from, SDL_GetError());
        c->failed = true;
    }
}

static SDL_EnumerationResult remove_entry(void *data, const char *dir, const char *name)
{
    (void)data;
    char path[2048];
    snprintf(path, sizeof path, "%s%s", dir, name);
    SDL_PathInfo info;
    if (SDL_GetPathInfo(path, &info) && info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(path, remove_entry, NULL);
    SDL_RemovePath(path);
    return SDL_ENUM_CONTINUE;
}

/* only ever game/, game.new/ and game.old/ in the data folder, and on
 * Android what the picker copied into import/ */
static void remove_tree(const char *dir)
{
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(dir, &info))
        return;
    if (info.type == SDL_PATHTYPE_DIRECTORY)
        SDL_EnumerateDirectory(dir, remove_entry, NULL);
    SDL_RemovePath(dir);
}

/* A map the player added to the old copy's WORLDS comes along: every release
 * under RecompLauncher installs again, and the copy it replaces is the only
 * place that has the map. */
static SDL_EnumerationResult keep_map(void *data, const char *dir, const char *name)
{
    Level *lv = data;
    size_t n = strlen(name);
    if (n < 5 || (SDL_strcasecmp(name + n - 4, ".SWD") && SDL_strcasecmp(name + n - 4, ".WLD")))
        return SDL_ENUM_CONTINUE;
    char *there = find_file(lv->to, name);
    free(there);
    if (there)
        return SDL_ENUM_CONTINUE;
    INFO("install: keeping the map %s", name);
    return copy_entry(data, dir, name);
}

static void keep_maps(Copy *c, const char *old_copy, const char *new_copy)
{
    char *from = find_file(old_copy, "WORLDS");
    if (!from)
        return;
    char to[1400];
    snprintf(to, sizeof to, "%s/WORLDS", new_copy);
    SDL_CreateDirectory(to);
    Level lv = {c, to, NULL};
    SDL_EnumerateDirectory(from, keep_map, &lv);
    free(from);
}

/* the config whose sha256 is the executable's, by file name */
static bool supported(const char *exe, char *config, size_t configsz, char digest[65])
{
    uint8_t *data;
    size_t size;
    if (!read_file(exe, &data, &size))
        return false;
    sha256_hex(data, size, digest);
    free(data);
    char dir[1100];
    snprintf(dir, sizeof dir, "%stcc/config", platform_base_dir());
    int n = 0;
    char **names = SDL_GlobDirectory(dir, "*.json", 0, &n);
    bool found = false;
    for (int i = 0; i < n && !found; i++) {
        char path[1400];
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        uint8_t *text;
        if (read_file(path, &text, &size)) {
            /* the 64 hex digits appear in no config but their own */
            if (strstr((const char *)text, digest)) {
                snprintf(config, configsz, "%s", names[i]);
                found = true;
            }
            free(text);
        }
    }
    SDL_free(names);
    return found;
}

bool module_installed(char *config, size_t configsz)
{
    const char *dir = module_installed_dir();
    char *exe = dir ? find_file(dir, "S2.EXE") : NULL;
    char digest[65];
    bool ok = exe && supported(exe, config, configsz, digest);
    free(exe);
    return ok;
}

/* reached headless or with --gen alone; the window has its own first start */
const char *module_game_dir(void)
{
    const char *dir = module_installed_dir();
    char *exe = dir ? find_file(dir, "S2.EXE") : NULL;
    if (!exe)
        fatal("there is no game to play yet: start ReSettlered II without options to choose "
              "your Siedler II folder, or give --install DIR, or play a folder with -g DIR");
    free(exe);
    return dir;
}

int module_install(const char *from, Progress *progress, char *err, size_t errsz)
{
    const char *to = module_installed_dir();
    if (!to) {
        snprintf(err, errsz, "no data folder to copy the game into: give --user-dir DIR");
        return LAUNCH_COPY_FAILED;
    }
    char *exe = find_file(from, "S2.EXE");
    if (!exe) {
        snprintf(err, errsz, "there is no S2.EXE in %s; choose the folder Die Siedler II is "
                 "installed in", from);
        return LAUNCH_NO_EXE;
    }
    char config[256], digest[65] = "";
    bool known = supported(exe, config, sizeof config, digest);
    free(exe);
    if (!known) {
        snprintf(err, errsz, "the S2.EXE in %s is not a version ReSettlered II knows (it plays "
                 "GOG's Die Siedler II Gold 1.51 in German, French, Polish and English (US)); "
                 "its sha256 is %s",
                 from, digest);
        return LAUNCH_UNKNOWN_EXE;
    }
    INFO("install: %s holds the version of config %s", from, config);

    /* everything needed is checked before anything is written */
    enum { NWANTED = sizeof wanted / sizeof wanted[0] };
    char *srcs[NWANTED];
    int missing = -1;
    for (size_t i = 0; i < NWANTED; i++) {
        srcs[i] = find_path(from, wanted[i].path);
        if (!srcs[i] && wanted[i].needed && missing < 0)
            missing = (int)i;
    }
    if (missing >= 0) {
        for (size_t i = 0; i < NWANTED; i++)
            free(srcs[i]);
        snprintf(err, errsz, "%s has no %s; choose the folder Die Siedler II is installed in",
                 from, wanted[missing].path);
        return LAUNCH_INCOMPLETE;
    }

    char staging[1200], old[1200];
    snprintf(staging, sizeof staging, "%s.new", to);
    snprintf(old, sizeof old, "%s.old", to);
    remove_tree(staging);
    remove_tree(old);
    uint64_t t0 = host_time_us();
    Copy c = {.progress = progress};
    if (progress) {
        uint64_t total = 0;
        for (size_t i = 0; i < NWANTED; i++)
            if (srcs[i])
                total += measure(srcs[i]);
        SDL_SetAtomicInt(&progress->total, (int)(total >> 10));
    }
    if (!SDL_CreateDirectory(staging)) {
        snprintf(c.err, sizeof c.err, "cannot create %s: %s", staging, SDL_GetError());
        c.failed = true;
    }
    for (size_t i = 0; i < NWANTED && !c.failed; i++) {
        char *src = srcs[i];
        if (!src)
            continue;
        /* the levels above it, as named here */
        char parent[1400];
        snprintf(parent, sizeof parent, "%s/%s", staging, wanted[i].path);
        char *leaf = strrchr(parent, '/');
        *leaf++ = 0;
        SDL_CreateDirectory(parent);
        *strrchr(src, '/') = 0;
        Level lv = {&c, parent, leaf};
        if (!SDL_EnumerateDirectory(src, copy_entry, &lv) && !c.failed) {
            snprintf(c.err, sizeof c.err, "cannot read %s: %s", src, SDL_GetError());
            c.failed = true;
        }
    }
    for (size_t i = 0; i < NWANTED; i++)
        free(srcs[i]);
    if (!c.failed)
        keep_maps(&c, to, staging);
    if (c.failed) {
        remove_tree(staging);
        snprintf(err, errsz, "%s", c.err);
        return LAUNCH_COPY_FAILED;
    }
    /* the copy and not the source, so a file lost on the way shows too */
    char lacks[400];
    if (!module_complete(staging, lacks, sizeof lacks)) {
        remove_tree(staging);
        snprintf(err, errsz, "missing: %s", lacks);
        return LAUNCH_INCOMPLETE;
    }
    /* The old copy steps aside until the new one is in its place, so a
     * failed rename leaves the old one playable. */
    SDL_PathInfo info;
    bool had_old = SDL_GetPathInfo(to, &info);
    if (had_old && !SDL_RenamePath(to, old)) {
        snprintf(err, errsz, "cannot move %s aside: %s", to, SDL_GetError());
        remove_tree(staging);
        return LAUNCH_COPY_FAILED;
    }
    if (!SDL_RenamePath(staging, to)) {
        snprintf(err, errsz, "cannot rename %s to %s: %s", staging, to, SDL_GetError());
        if (had_old)
            SDL_RenamePath(old, to);
        remove_tree(staging);
        return LAUNCH_COPY_FAILED;
    }
    remove_tree(old);
    INFO("install: copied %u files (%llu MB) from %s to %s in %llu ms", c.files,
         (unsigned long long)(c.bytes >> 20), from, to,
         (unsigned long long)((host_time_us() - t0) / 1000));
    return 0;
}

#ifdef __ANDROID__
void module_import_remove(const char *dir)
{
    remove_tree(dir);
}
#endif
