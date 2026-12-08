/* Downloads for the launcher: the updater's releases and the SoundFont.
 *
 * The system's curl fetches: Windows 10 and 11 and macOS ship it, Linux
 * systems nearly always have it, and the program needs no TLS code of its
 * own. It runs as a background process, so Windows opens no console window
 * for it; such a process gives no exit code, so curl writes what it
 * fetched and its error message into files. Android has no curl: Java's
 * HTTPS fetches there (android_fetch). */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "net.h"
#include "rt.h"

bool net_spawn(const char *const *args, bool wait)
{
    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)args);
    SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_BACKGROUND_BOOLEAN, true);
    SDL_Process *p = SDL_CreateProcessWithProperties(props);
    SDL_DestroyProperties(props);
    if (!p)
        return false;
    if (wait)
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
    if (!net_spawn(args, true)) {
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
