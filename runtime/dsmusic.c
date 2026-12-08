/* The music of Die Siedler DS, for the music setting "Siedler DS"
 * (MUSIC_DS). The DS version has two pieces of its own, recorded as WAV
 * files in its NitroFS (data/music/menu.wav and game.wav, 11025 Hz mono,
 * 16 bit); dsmaps.c copies them from the player's cartridge image into
 * dsmusic/ in the data folder, next to the maps.
 *
 * The menu piece plays in the menus and the game piece in a game, each in
 * a loop. patches/s2/discord.c knows which of the two is on the screen
 * and says so through dsmusic_scene().
 *
 * The game's own sequencer keeps running and sends its MIDI here instead
 * of to a synthesizer (music.c), so its music switch still works: while
 * notes arrive the DS piece plays, and when they stop for a while, because
 * the player turned the music off in the game, it fades out. Its volume
 * is the game's music volume, which music.c reads from the MIDI. */
#include <SDL3/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "rt.h"
#include "wav.h"

/* longer than a rest inside a song, shorter than the player waits for the
 * music to stop */
#define SILENT_US 4000000
/* full volume to nothing, in seconds */
#define FADE_S 1.5f

typedef struct {
    int16_t *pcm;
    size_t frames;
    int rate;
} Piece;

enum { PIECE_MENU, PIECE_GAME, NPIECES };
static const char *const files[NPIECES] = {"MENU.WAV", "GAME.WAV"};

static Piece pieces[NPIECES];
static SDL_AudioStream *stream;
static bool opened;
static Wav *wav;                    /* --wav: what is played, for tests */

/* read by the audio thread, written by the game's thread */
static SDL_AtomicInt want;          /* the scene's piece, or -1 */
static SDL_AtomicInt last_note_ms;  /* host time of the last note-on */
static SDL_AtomicInt volume;        /* the game's, 0-127 as MIDI controller 7 */

/* owned by the audio thread */
static int playing = -1;
static size_t pos;
static float gain;

static void path_of(int k, char *out, size_t outsz)
{
    const char *dir = user_dir();
    snprintf(out, outsz, "%sdsmusic/%s", dir ? dir : "", files[k]);
}

/* A 16-bit mono PCM WAV, as the DS has them, or nothing. */
static bool load(int k)
{
    char path[1200];
    path_of(k, path, sizeof path);
    size_t n = 0;
    uint8_t *d = SDL_LoadFile(path, &n);
    if (!d)
        return false;
    bool ok = false;
    int rate = 0;
    if (n >= 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WAVE", 4)) {
        size_t p = 12;
        while (p + 8 <= n) {
            uint32_t len = le32(d + p + 4);
            if (len > n - p - 8)
                len = (uint32_t)(n - p - 8);
            const uint8_t *c = d + p + 8;
            if (!memcmp(d + p, "fmt ", 4) && len >= 16) {
                if (le16(c) != 1 || le16(c + 2) != 1 || le16(c + 14) != 16)
                    break;
                rate = (int)le32(c + 4);
            } else if (!memcmp(d + p, "data", 4) && rate > 0) {
                pieces[k].frames = len / 2;
                pieces[k].pcm = malloc(len ? len : 1);
                if (pieces[k].pcm) {
                    memcpy(pieces[k].pcm, c, len);
                    pieces[k].rate = rate;
                    ok = pieces[k].frames > 0;
                }
                break;
            }
            p += 8 + len + (len & 1);
        }
    }
    SDL_free(d);
    if (!ok)
        WARN("%s is not a WAV file of the DS music", path);
    return ok;
}

bool dsmusic_imported(void)
{
    for (int k = 0; k < NPIECES; k++) {
        char path[1200];
        path_of(k, path, sizeof path);
        if (!SDL_GetPathInfo(path, NULL))
            return false;
    }
    return true;
}

/* SDL audio thread, stream locked. Both pieces have the DS's rate; the
 * stream converts it to the device's. */
static void SDLCALL render(void *user, SDL_AudioStream *s, int need, int total)
{
    (void)user;
    (void)total;
    int target = SDL_GetAtomicInt(&want);
    int quiet_ms = (int)(host_time_us() / 1000) - SDL_GetAtomicInt(&last_note_ms);
    bool sounding = quiet_ms >= 0 && quiet_ms < SILENT_US / 1000;
    float step = 1.f / (FADE_S * pieces[PIECE_MENU].rate);
    /* General MIDI makes controller 7 a square law, so the DS piece gets
     * as loud as the game's music would */
    float v = SDL_GetAtomicInt(&volume) / 127.f;
    v *= v;
    int16_t buf[1024];
    while (need > 0) {
        int frames = need / 2;
        if (frames > 1024)
            frames = 1024;
        if (frames == 0)
            frames = 1;
        for (int i = 0; i < frames; i++) {
            /* another piece starts from its beginning once this one is out */
            if (playing != target && gain <= 0) {
                playing = target;
                pos = 0;
            }
            float to = (playing == target && playing >= 0 && sounding) ? 1.f : 0.f;
            gain += gain < to ? step : gain > to ? -step : 0;
            if (gain < 0)
                gain = 0;
            if (gain > 1)
                gain = 1;
            int16_t x = 0;
            if (playing >= 0 && pieces[playing].pcm) {
                const Piece *p = &pieces[playing];
                x = (int16_t)(p->pcm[pos] * gain * v);
                if (++pos >= p->frames)
                    pos = 0;
            }
            buf[i] = x;
        }
        SDL_PutAudioStreamData(s, buf, frames * 2);
        if (wav)
            wav_write(wav, buf, (size_t)frames * 2);
        need -= frames * 2;
    }
}

bool dsmusic_open(void)
{
    if (opened)
        return stream != NULL;
    opened = true;
    SDL_SetAtomicInt(&want, -1);
    SDL_SetAtomicInt(&last_note_ms, -SILENT_US);
    SDL_SetAtomicInt(&volume, 127);
    if (!load(PIECE_MENU) || !load(PIECE_GAME)) {
        WARN("the music of Die Siedler DS is not in the data folder; import the "
             "cartridge image again in the launcher (Maps)");
        return false;
    }
    if (pieces[PIECE_MENU].rate != pieces[PIECE_GAME].rate)
        WARN("the two DS pieces differ in rate, the game piece plays at %d Hz",
             pieces[PIECE_MENU].rate);
    SDL_AudioSpec spec = {SDL_AUDIO_S16LE, 1, pieces[PIECE_MENU].rate};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, render, NULL);
    if (!stream) {
        WARN("cannot open audio for the DS music: %s", SDL_GetError());
        return false;
    }
    if (opt_wav) {
        char wpath[1024];
        snprintf(wpath, sizeof wpath, "%s.music.wav", opt_wav);
        wav = wav_open(wpath, pieces[PIECE_MENU].rate, 1, 16);
    }
    SDL_ResumeAudioStreamDevice(stream);
    INFO("music: Die Siedler DS");
    return true;
}

void dsmusic_scene(int scene)
{
    static int last = -1;
    if (scene != last)
        DEBUG("DS music: scene %d", scene);
    last = scene;
    SDL_SetAtomicInt(&want, scene == DSMUSIC_MENUS ? PIECE_MENU : scene == DSMUSIC_GAME ? PIECE_GAME : -1);
}

void dsmusic_volume(int cc7)
{
    if (SDL_GetAtomicInt(&volume) != cc7)
        DEBUG("DS music: volume %d", cc7);
    SDL_SetAtomicInt(&volume, cc7);
}

void dsmusic_note(void)
{
    SDL_SetAtomicInt(&last_note_ms, (int)(host_time_us() / 1000));
}

void dsmusic_close(void)
{
    if (stream)
        SDL_DestroyAudioStream(stream);
    stream = NULL;
    wav_close(wav);
    wav = NULL;
}
