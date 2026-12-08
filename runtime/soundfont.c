/* The SoundFont General MIDI plays with, in USER_SOUNDFONTS of the data
 * folder: one the player chose, or GeneralUser GS from this project's
 * copy. A new one replaces what was there only once it is complete. */
#include <stdio.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "../recomp/recomp.h"
#include "launcher.h"
#include "net.h"
#include "rt.h"

bool has_sf2_end(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && !SDL_strcasecmp(name + n - 4, ".sf2");
}

/* where a SoundFont arrives before it takes the old one's place */
static void soundfont_part(const char *data_dir, char *out, size_t size, const char *file)
{
    snprintf(out, size, "%s" USER_SOUNDFONTS "/%s", data_dir, file);
}

/* new.part (and license.part) of USER_SOUNDFONTS in place of everything
 * else there, under name: with two SoundFonts there, music.c would play
 * whichever it finds first */
static int soundfont_take(const char *data_dir, const char *name, bool license, char *err, size_t errsz)
{
    char dir[1200], from[1300], to[1600];
    snprintf(dir, sizeof dir, "%s" USER_SOUNDFONTS, data_dir);
    /* The new one takes its name before the others go, so a failed rename
     * leaves the player the SoundFont they had. */
    soundfont_part(data_dir, from, sizeof from, "new.part");
    soundfont_part(data_dir, to, sizeof to, name);
    if (!SDL_RenamePath(from, to)) {
        snprintf(err, errsz, "cannot rename %s to %s: %s", from, to, SDL_GetError());
        SDL_RemovePath(from);
        return LAUNCH_COPY_FAILED;
    }
    INFO("soundfont: now %s", to);
    if (license) {
        soundfont_part(data_dir, from, sizeof from, "license.part");
        soundfont_part(data_dir, to, sizeof to, GUGS_LICENSE);
        if (!SDL_RenamePath(from, to))
            WARN("soundfont: cannot keep the license text: %s", SDL_GetError());
    }
    int n = 0;
    char **old = SDL_GlobDirectory(dir, "*", 0, &n);
    for (int i = 0; i < n; i++) {
        size_t len = strlen(old[i]);
        /* in any case: Windows and macOS see Name.sf2 and name.SF2 as one
         * file, which the rename has just replaced */
        if (!SDL_strcasecmp(old[i], name) || (license && !SDL_strcasecmp(old[i], GUGS_LICENSE)))
            continue;
        if (len < 5 || strcmp(old[i] + len - 5, ".part")) {
            snprintf(to, sizeof to, "%s/%s", dir, old[i]);
            SDL_RemovePath(to);
        }
    }
    SDL_free(old);
    return 0;
}

/* A SoundFont the player chose, copied in under its own name. SDL reads
 * Android's content:// URIs itself. */
int soundfont_import(const char *data_dir, const char *file, char *name, size_t namesz, char *err, size_t errsz)
{
    SDL_IOStream *in = SDL_IOFromFile(file, "rb");
    if (!in) {
        snprintf(err, errsz, "cannot read %s: %s", file, SDL_GetError());
        return LAUNCH_COPY_FAILED;
    }
    /* a SoundFont 2 file is a RIFF file of the form sfbk */
    uint8_t head[12];
    if (SDL_ReadIO(in, head, sizeof head) != sizeof head || memcmp(head, "RIFF", 4) ||
        memcmp(head + 8, "sfbk", 4)) {
        SDL_CloseIO(in);
        snprintf(err, errsz, "%s is no SoundFont 2 file (RIFF form sfbk)", file);
        return LAUNCH_NOT_SOUNDFONT;
    }
    char dir[1200], part[1300];
    snprintf(dir, sizeof dir, "%s" USER_SOUNDFONTS, data_dir);
    SDL_CreateDirectory(dir);
    soundfont_part(data_dir, part, sizeof part, "new.part");
    SDL_IOStream *out = SDL_IOFromFile(part, "wb");
    bool ok = out && SDL_WriteIO(out, head, sizeof head) == sizeof head;
    char buf[65536];
    size_t got;
    while (ok && (got = SDL_ReadIO(in, buf, sizeof buf)) > 0)
        ok = SDL_WriteIO(out, buf, got) == got;
    if (SDL_GetIOStatus(in) == SDL_IO_STATUS_ERROR)
        ok = false;
    SDL_CloseIO(in);
    if (out && !SDL_CloseIO(out))
        ok = false;
    if (!ok) {
        snprintf(err, errsz, "cannot copy %s to %s: %s", file, part, SDL_GetError());
        SDL_RemovePath(part);
        return LAUNCH_COPY_FAILED;
    }
    file_name(file, name, namesz - 4);
    if (!*name)
        snprintf(name, namesz - 4, "SoundFont");
    if (!has_sf2_end(name))
        strcat(name, ".sf2");
    return soundfont_take(data_dir, name, false, err, errsz);
}

/* GeneralUser GS from this project's copy, checked against its sha256,
 * with its license text */
int soundfont_download(const char *data_dir, char *name, size_t namesz, char *err, size_t errsz)
{
    const char *base = SDL_getenv("S2R_SOUNDFONT_URL");
    if (!base || !base[0])
        base = GUGS_URL;
    char dir[1200], part[1300], url[1400];
    snprintf(dir, sizeof dir, "%s" USER_SOUNDFONTS, data_dir);
    SDL_CreateDirectory(dir);
    soundfont_part(data_dir, part, sizeof part, "new.part");
    snprintf(url, sizeof url, "%s/" GUGS_FILE, base);
    INFO("soundfont: downloading %s", url);
    if (!net_fetch(url, part, "*/*", err, errsz)) {
        SDL_RemovePath(part);
        return LAUNCH_DOWNLOAD_FAILED;
    }
    size_t size = 0;
    uint8_t *data = SDL_LoadFile(part, &size);
    char digest[65] = "";
    if (data)
        sha256_hex(data, size, digest);
    SDL_free(data);
    if (strcmp(digest, GUGS_SHA256)) {
        snprintf(err, errsz, "%s is not GeneralUser GS 2.0.3 (%zu bytes, sha256 %s)", url, size, digest);
        SDL_RemovePath(part);
        return LAUNCH_DOWNLOAD_FAILED;
    }
    /* without its license text the SoundFont plays all the same */
    char lpart[1300], lerr[600];
    soundfont_part(data_dir, lpart, sizeof lpart, "license.part");
    snprintf(url, sizeof url, "%s/" GUGS_LICENSE, base);
    bool license = net_fetch(url, lpart, "*/*", lerr, sizeof lerr);
    if (!license)
        WARN("soundfont: no license text: %s", lerr);
    snprintf(name, namesz, GUGS_FILE);
    return soundfont_take(data_dir, GUGS_FILE, license, err, errsz);
}

/* of the running download, 0 to 1 */
float soundfont_progress(const char *data_dir)
{
    char part[1300];
    soundfont_part(data_dir, part, sizeof part, "new.part");
    SDL_PathInfo info;
    if (!SDL_GetPathInfo(part, &info))
        return 0;
    return SDL_min(1.f, (float)info.size / GUGS_SIZE);
}
