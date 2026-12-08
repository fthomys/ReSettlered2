/* Updates of the launcher program from GitHub.
 *
 * Two channels: stable reads the latest release, nightly the pre-release
 * tagged "nightly" that the CI makes anew for every push to main
 * (.github/workflows/build.yml). Each release's notes end with a line the
 * CI writes,
 *   <!-- resettlered-build sha=abc1234 time=1733420000 version=v0.2.0 -->
 * the commit and its time, so a build knows whether a release is newer than
 * itself: a commit other than its own, made later than its own. The asset
 * for this system is the installer on Windows, the AppImage on Linux and
 * the DMG on macOS. A download runs only when its sha256 matches the
 * digest GitHub lists for the asset, so a file changed on the way or in
 * the CDN's cache is refused; one put into the release itself is not.
 *
 * The system's curl talks to GitHub: Windows 10 and 11 and macOS ship it,
 * Linux systems nearly always have it, and the program needs no TLS code of
 * its own. It runs as a background process, so Windows opens no console
 * window for it; such a process gives no exit code, so curl writes what it
 * fetched and its error message into files.
 *
 * Installing: on Windows the installer runs silently over the installed
 * program (it keeps the folder of the earlier install) and starts it again;
 * the launcher quits at once so the installer can replace its files. On
 * Linux the new AppImage replaces the old one, on macOS the app is copied
 * out of the DMG over the old one; then the new one is started.
 *
 * Android has no curl and an app may not replace itself: the release's
 * description comes through Java's HTTPS (android_fetch), and the update
 * button opens the APK's link in the browser, whose download the system's
 * installer puts over the app (the same key signs every build). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#ifndef _WIN32
#include <sys/stat.h>
#endif

#include "../recomp/recomp.h"
#include "rt.h"
#include "update.h"

#define API "https://api.github.com/repos/fthomys/ReSettlered2"

#if defined(_WIN32)
#define ASSET_SUFFIX "-windows-x86_64-setup.exe"
#elif defined(__ANDROID__) && defined(__x86_64__)
#define ASSET_SUFFIX "-android-x86_64.apk"
#elif defined(__ANDROID__)
#define ASSET_SUFFIX "-android-arm64.apk"
#elif defined(__APPLE__) && defined(__x86_64__)
#define ASSET_SUFFIX "-macos-x86_64.dmg"
#elif defined(__APPLE__)
#define ASSET_SUFFIX "-macos-arm64.dmg"
#else
#define ASSET_SUFFIX "-linux-x86_64.AppImage"
#endif

static SDL_AtomicInt state;
static SDL_Thread *thread;
static int channel;
static char dir[1100];              /* <data folder>/update/ */
static char version[96], err[600];
static char url[1200], file[1400];
static char digest[65];             /* the asset's sha256 as GitHub lists it */
static long long size;

static void fail(const char *fmt, const char *arg)
{
    snprintf(err, sizeof err, fmt, arg ? arg : "");
    WARN("update: %s", err);
    SDL_SetAtomicInt(&state, UPD_FAILED);
}

bool update_possible(void)
{
    if (SDL_getenv("S2R_UPDATE_URL"))
        return true;            /* tests/update-standin */
#if defined(_WIN32)
    /* the installer leaves its uninstaller next to the program */
    char path[1200];
    snprintf(path, sizeof path, "%sunins000.exe", SDL_GetBasePath());
    return SDL_GetPathInfo(path, NULL);
#elif defined(__ANDROID__)
    return true;                /* every APK comes from the CI */
#elif defined(__APPLE__)
    return strstr(SDL_GetBasePath(), ".app/Contents/Resources") != NULL;
#else
    const char *a = SDL_getenv("APPIMAGE");
    return a && a[0];
#endif
}

/* Runs a program in the background and waits for it; false when it could
 * not start. */
static bool run(const char *const *args)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p)
        return false;
    SDL_WaitProcess(p, true, NULL);
    SDL_DestroyProcess(p);
    return true;
}

bool net_fetch(const char *from, const char *out, const char *accept, char *e, size_t esz)
{
    char errfile[1300];
    snprintf(errfile, sizeof errfile, "%s.err", out);
    SDL_RemovePath(out);
    SDL_RemovePath(errfile);
#ifdef __ANDROID__
    const char *a = android_fetch(from, out, accept);
    if (a)
        snprintf(e, esz, "%s", a);
    return !a;
#endif
    char header[200];
    snprintf(header, sizeof header, "Accept: %s", accept);
    /* The download replaces the program, so it comes over HTTPS only and
     * a link from the release cannot point curl at anything else; the
     * test stand-ins are file:// folders. A stalled transfer ends instead
     * of hanging the check forever. */
    bool standin = SDL_getenv("S2R_UPDATE_URL") || SDL_getenv("S2R_SOUNDFONT_URL");
    const char *args[] = {"curl", "-fsSL", "--proto", standin ? "=https,file" : "=https",
                          "--proto-redir", "=https", "--connect-timeout", "15",
                          "--speed-limit", "1024", "--speed-time", "30", "-A", "ReSettlered2",
                          "-H", header, "-o", out, "--stderr", errfile, "--", from, NULL};
    if (!run(args)) {
        snprintf(e, esz, "curl: %s", SDL_GetError());
        return false;
    }
    /* With -sS curl writes to errfile only on an error, and a transfer cut
     * off halfway leaves a partial file in out, so any message there is a
     * failure. */
    size_t errlen = 0;
    char *msg = SDL_LoadFile(errfile, &errlen);
    SDL_PathInfo info;
    bool ok = !(msg && errlen) && SDL_GetPathInfo(out, &info) && info.size > 0;
    if (!ok) {
        if (msg)
            msg[strcspn(msg, "\r\n")] = 0;
        snprintf(e, esz, "%s", msg && msg[0] ? msg : "curl gave nothing");
    }
    SDL_free(msg);
    SDL_RemovePath(errfile);
    return ok;
}

/* false with err set when nothing came */
static bool fetch(const char *from, const char *out, bool json)
{
    char e[600];
    if (net_fetch(from, out, json ? "application/vnd.github+json" : "*/*", e, sizeof e))
        return true;
    fail("%s", e);
    return false;
}

static int SDLCALL check_thread(void *data)
{
    (void)data;
    const char *base = SDL_getenv("S2R_UPDATE_URL");
    snprintf(url, sizeof url, "%s/releases/%s", base ? base : API,
             channel == UPDATE_NIGHTLY ? "tags/nightly" : "latest");
    char out[1200];
    snprintf(out, sizeof out, "%srelease.json", dir);
    if (!fetch(url, out, true))
        return 0;
    char *text = SDL_LoadFile(out, NULL);
    char perr[200];
    snprintf(perr, sizeof perr, "%s", SDL_GetError());
    Json *j = text ? json_parse(text, perr, sizeof perr) : NULL;
    SDL_free(text);
    if (!j) {
        fail("GitHub's answer: %s", perr);
        return 0;
    }
    const Json *body = json_get(j, "body"), *assets = json_get(j, "assets");
    const char *mark = body && body->type == J_STR ? strstr(body->str, "resettlered-build ") : NULL;
    char sha[16] = "";
    long long t = 0;
    version[0] = 0;
    if (!mark || sscanf(mark, "resettlered-build sha=%15s time=%lld version=%95s", sha, &t, version) != 3) {
        json_free(j);
        fail("%s", "the release does not say which build it is");
        return 0;
    }
    url[0] = digest[0] = 0;
    size = 0;
    for (size_t i = 0; assets && assets->type == J_ARR && i < assets->n; i++) {
        const Json *name = json_get(assets->items[i], "name"), *link = json_get(assets->items[i], "browser_download_url");
        size_t len = name && name->type == J_STR ? strlen(name->str) : 0;
        /* the name becomes a file in the update folder */
        if (len && (strpbrk(name->str, "/\\") || strstr(name->str, "..")))
            continue;
        if (len > strlen(ASSET_SUFFIX) && !strcmp(name->str + len - strlen(ASSET_SUFFIX), ASSET_SUFFIX) &&
            link && link->type == J_STR) {
            snprintf(url, sizeof url, "%s", link->str);
            size = json_int(json_get(assets->items[i], "size"));
            snprintf(file, sizeof file, "%s%s", dir, name->str);
            const Json *d = json_get(assets->items[i], "digest");
            digest[0] = 0;
            if (d && d->type == J_STR && !strncmp(d->str, "sha256:", 7) && strlen(d->str + 7) == 64)
                for (int k = 0; k <= 64; k++)
                    digest[k] = (char)SDL_tolower((unsigned char)d->str[7 + k]);
        }
    }
    json_free(j);
    /* the same commit, or one older than this build: nothing to do */
    size_t own = strcspn(rt_revision, "+");
    bool same = own >= 7 && !strncmp(sha, rt_revision, own < strlen(sha) ? own : strlen(sha));
    INFO("update: %s offers %s (%s), this is %s", channel == UPDATE_NIGHTLY ? "nightly" : "stable",
         version, sha, rt_revision);
    if (same || t <= rt_revision_time || !url[0]) {
        SDL_SetAtomicInt(&state, UPD_CURRENT);
        return 0;
    }
    SDL_SetAtomicInt(&state, UPD_AVAILABLE);
    return 0;
}

static bool start_detached(const char *const *args)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p)
        return false;
    SDL_DestroyProcess(p);      /* it runs on after this program quits */
    return true;
}

#if defined(__APPLE__)
/* the .app around this program, from .../X.app/Contents/Resources/ */
static bool own_bundle(char *out, size_t n)
{
    const char *base = SDL_GetBasePath();
    const char *end = strstr(base, ".app/Contents/Resources");
    if (!end)
        return false;
    snprintf(out, n, "%.*s.app", (int)(end - base), base);
    return true;
}

static SDL_EnumerationResult SDLCALL find_app(void *data, const char *d, const char *name)
{
    size_t len = strlen(name);
    if (len > 4 && !strcmp(name + len - 4, ".app")) {
        snprintf(data, 1400, "%s%s", d, name);
        return SDL_ENUM_SUCCESS;
    }
    return SDL_ENUM_CONTINUE;
}
#endif

static bool install(void)
{
#if defined(_WIN32)
    /* /RELAUNCH=1 makes packaging/windows/installer.iss start the program
     * after a silent install */
    const char *args[] = {file, "/SILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/SP-",
                          "/CLOSEAPPLICATIONS", "/RELAUNCH=1", NULL};
    if (!start_detached(args)) {
        fail("cannot start the installer: %s", SDL_GetError());
        return false;
    }
    return true;
#elif defined(__APPLE__)
    char bundle[1200], mnt[1200], app[1400] = "", fresh[1300], old[1300];
    if (!own_bundle(bundle, sizeof bundle)) {
        fail("%s", "this program is not inside an app");
        return false;
    }
    snprintf(mnt, sizeof mnt, "%smnt", dir);
    snprintf(fresh, sizeof fresh, "%s.new", bundle);
    snprintf(old, sizeof old, "%s.old", bundle);
    SDL_CreateDirectory(mnt);
    const char *attach[] = {"hdiutil", "attach", "-nobrowse", "-readonly", "-noautoopen",
                            "-mountpoint", mnt, file, NULL};
    const char *detach[] = {"hdiutil", "detach", "-quiet", mnt, NULL};
    const char *rm_fresh[] = {"rm", "-rf", fresh, NULL}, *rm_old[] = {"rm", "-rf", old, NULL};
    run(rm_fresh);
    run(rm_old);
    if (!run(attach) || !SDL_EnumerateDirectory(mnt, find_app, app) || !app[0]) {
        run(detach);
        fail("%s", "cannot open the downloaded DMG");
        return false;
    }
    const char *copy[] = {"ditto", app, fresh, NULL};
    bool copied = run(copy);
    run(detach);
    SDL_PathInfo info;
    if (!copied || !SDL_GetPathInfo(fresh, &info) || rename(bundle, old)) {
        fail("cannot replace %s", bundle);
        return false;
    }
    if (rename(fresh, bundle)) {
        /* the old app steps back in, or the player is left without one */
        rename(old, bundle);
        fail("cannot replace %s", bundle);
        return false;
    }
    run(rm_old);
    const char *open[] = {"open", "-n", bundle, NULL};
    start_detached(open);
    return true;
#else
    const char *target = SDL_getenv("APPIMAGE");
    if (!target || !target[0]) {
        fail("%s", "this program is not an AppImage");
        return false;
    }
    if (chmod(file, 0755) || rename(file, target)) {
        fail("cannot replace %s", target);
        return false;
    }
    const char *args[] = {target, NULL};
    start_detached(args);
    return true;
#endif
}

static int SDLCALL install_thread(void *data)
{
    (void)data;
    if (!fetch(url, file, false))
        return 0;
    SDL_PathInfo info;
    if (size > 0 && (!SDL_GetPathInfo(file, &info) || (long long)info.size != size)) {
        fail("%s", "the download is incomplete");
        return 0;
    }
    /* Releases made before GitHub listed digests have none; an update
     * that cannot be checked is not installed. */
    if (!digest[0]) {
        SDL_RemovePath(file);
        fail("%s", "the release lists no sha256 for the download");
        return 0;
    }
    size_t n;
    void *bytes = SDL_LoadFile(file, &n);
    char got[65] = "";
    if (bytes)
        sha256_hex(bytes, n, got);
    SDL_free(bytes);
    if (strcmp(got, digest)) {
        SDL_RemovePath(file);
        fail("%s", "the download's sha256 does not match the release");
        return 0;
    }
    SDL_SetAtomicInt(&state, UPD_INSTALLING);
    INFO("update: installing %s", version);
    if (install())
        SDL_SetAtomicInt(&state, UPD_RESTART);
    return 0;
}

static void start(SDL_ThreadFunction fn, UpdateState s)
{
    if (thread)
        return;
    SDL_SetAtomicInt(&state, s);
    thread = SDL_CreateThread(fn, "update", NULL);
    if (!thread)
        fail("cannot start a thread: %s", SDL_GetError());
}

void update_check(int ch, const char *data_dir)
{
    if (ch == UPDATE_OFF || thread)
        return;
    channel = ch;
    snprintf(dir, sizeof dir, "%supdate/", data_dir);
    SDL_CreateDirectory(dir);
    start(check_thread, UPD_CHECKING);
}

void update_start(void)
{
    if (update_state() != UPD_AVAILABLE)
        return;
#ifdef __ANDROID__
    /* an app may not replace itself: the browser downloads the APK, and
     * the system's installer puts it over this one when it is tapped (the
     * same key signs every build) */
    if (!SDL_OpenURL(url))
        fail("cannot open the download: %s", SDL_GetError());
    return;
#endif
#if !defined(_WIN32) && !defined(__APPLE__)
    /* next to the AppImage, so the finished file can be renamed over it */
    const char *a = SDL_getenv("APPIMAGE");
    if (a && a[0])
        snprintf(file, sizeof file, "%s.update", a);
#endif
    start(install_thread, UPD_DOWNLOADING);
}

UpdateState update_state(void)
{
    UpdateState s = SDL_GetAtomicInt(&state);
    if (thread && s != UPD_CHECKING && s != UPD_DOWNLOADING && s != UPD_INSTALLING) {
        SDL_WaitThread(thread, NULL);
        thread = NULL;
    }
    return s;
}

const char *update_version(void)
{
    return version;
}

const char *update_error(void)
{
    return err;
}

float update_progress(void)
{
    SDL_PathInfo info;
    if (SDL_GetAtomicInt(&state) != UPD_DOWNLOADING || size <= 0 || !SDL_GetPathInfo(file, &info))
        return -1;
    return (float)info.size / (float)size;
}
