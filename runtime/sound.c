/* The Miles AIL 3 sound drivers.
 *
 * The game's AIL library loads a real-mode driver file (DRIVERS\*.DIG for
 * digital audio, *.MDI for music) into DOS memory, points int 66h at it and
 * then talks to it through DPMI 0300h with AX = function, BX = driver
 * number.
 *
 * Digital audio and General MIDI music are answered here without running
 * the driver; the file only provides the header AIL inspects. AIL mixes
 * into two halves of a buffer in DOS memory. The driver plays them
 * alternately and toggles active_buffer in its state table whenever a half
 * is done; AIL's timer routine sees that and refills the finished half.
 * Here the SDL audio thread consumes the halves. Music arrives as complete
 * MIDI messages for the synthesizer in music.c.
 *
 * The FM music drivers (SBPRO2.MDI, ADLIB.MDI, ...) translate MIDI into
 * OPL register writes with their own instrument banks. Those are
 * recompiled from the original files (config "music_drivers") and run as
 * they are, writing to the chip in opl.c. */
#include <SDL3/SDL.h>
#include <string.h>

#include "module.h"
#include "rt.h"
#include "wav.h"

const char *opt_wav;
int opt_music = MUSIC_AUTO;

void music_reset(void);
void music_message(const uint8_t *msg, int len);
bool music_available(void);

/* Driver function numbers (AX) */
enum {
    DRV_INIT = 0x300, DRV_GET_INFO, DRV_SERVE, DRV_PARSE_ENV, DRV_VERIFY_IO, DRV_INIT_DEV,
    DRV_SHUTDOWN_DEV,
    DIG_HW_VOLUME = 0x400, DIG_START_P_CMD, DIG_STOP_P_REQ, DIG_START_R_CMD, DIG_STOP_R_REQ, DIG_VSE,
    MDI_HW_VOLUME = 0x500, MDI_INIT_INS_MGR, MDI_MIDI_XMIT, MDI_INSTALL_T_SET, MDI_GET_T_STATUS,
    MDI_PROT_UNPROT_T, MDI_VSE,
};

/* VDI_HDR fields at the start of every driver file */
#define HDR_SERVICE_RATE 0x2E
#define HDR_DRIVER_NUM   0x32
#define HDR_PREV_ISR     0x36
#define HDR_NAME         0xBA

/* Our descriptor/state tables live in otherwise unused upper memory. */
#define SND_SEG     0xC800u
#define SND_LIN     (SND_SEG << 4)
#define DIG_DDT     0x000
#define DIG_DST     0x100
#define MDI_DDT     0x200
#define MDI_DST     0x300      /* 256 bytes of paths, then 512 bytes of MIDI data */

/* Digital driver description table, as the Sound Blaster 16 driver
 * reports it: formats 0-3 (8/16 bit, mono/stereo) at 11025-44100 Hz. */
static const uint8_t dig_ddt[] = {
    1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0x11, 0x2b, 0x22, 0x56, 0x44, 0xac, 0x80, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00,
    0x11, 0x2b, 0x22, 0x56, 0x44, 0xac, 0x00, 0x02, 0x00, 0x40, 0x01, 0x00, 0x00, 0x00,
    0x11, 0x2b, 0x22, 0x56, 0x44, 0xac, 0x00, 0x02, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00,
    0x11, 0x2b, 0x22, 0x56, 0x44, 0xac, 0x00, 0x02, 0x00, 0x40, 0x01, 0x00, 0x00, 0x00,
};

static SDL_AudioStream *dig_stream;
static SDL_AudioSpec dig_spec;
static Wav *wav_out;
static bool wav_started;

/* Playback state shared with the audio thread (guarded by the stream lock) */
static bool dig_playing;
static uint32_t dig_buf[2];
static uint32_t dig_half;
static uint32_t dig_pos;
static int dig_active;

/* Runs on the SDL audio thread with the stream locked. */
static void SDLCALL dig_feed(void *user, SDL_AudioStream *s, int need, int total)
{
    (void)user;
    (void)total;
    while (need > 0) {
        if (!dig_playing || !dig_half) {
            uint8_t silence[512];
            int n = need < (int)sizeof silence ? need : (int)sizeof silence;
            memset(silence, SDL_GetSilenceValueForFormat(dig_spec.format), (size_t)n);
            SDL_PutAudioStreamData(s, silence, n);
            need -= n;
            continue;
        }
        uint32_t left = dig_half - dig_pos;
        uint32_t n = (uint32_t)need < left ? (uint32_t)need : left;
        const uint8_t *src = MEM + dig_buf[dig_active] + dig_pos;
        SDL_PutAudioStreamData(s, src, (int)n);
        if (wav_out) {
            wav_write(wav_out, src, n);
            wav_started = true;
        }
        dig_pos += n;
        need -= (int)n;
        if (dig_pos == dig_half) {
            dig_pos = 0;
            dig_active ^= 1;
            WW(SND_LIN + DIG_DST + 8, (uint16_t)dig_active);
        }
    }
}

/* Without an audio device there is no native driver behind the Miles
 * driver tables, which stay empty; the game then runs as with --nosound
 * (runtime/dos.c hides the driver configuration) instead of loading a
 * driver that reports no format and fails in AIL. */
void sound_init(void)
{
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        WARN("no audio: %s", SDL_GetError());
        opt_sound = false;
        return;
    }
    dig_spec = (SDL_AudioSpec){SDL_AUDIO_S16LE, 2, 22050};
    dig_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &dig_spec, dig_feed, NULL);
    if (!dig_stream) {
        WARN("cannot open audio device: %s", SDL_GetError());
        opt_sound = false;
        return;
    }
    if (opt_wav)
        wav_out = wav_open(opt_wav, dig_spec.freq, dig_spec.channels, 16);
    SDL_ResumeAudioStreamDevice(dig_stream);
    memcpy(MEM + SND_LIN + DIG_DDT, dig_ddt, sizeof dig_ddt);
}

Wav *wav_open_music(int rate, int channels)
{
    if (!opt_wav)
        return NULL;
    char path[1024];
    snprintf(path, sizeof path, "%s.music.wav", opt_wav);
    return wav_open(path, rate, channels, 16);
}

void music_shutdown(void);
void opl_shutdown(void);

void sound_shutdown(void)
{
    music_shutdown();
    opl_shutdown();
    if (dig_stream)
        SDL_LockAudioStream(dig_stream);
    wav_close(wav_out);
    wav_out = NULL;
    if (dig_stream)
        SDL_UnlockAudioStream(dig_stream);
}

static uint32_t far_lin(uint32_t lin_of_ptr)
{
    return ((uint32_t)RW(lin_of_ptr + 2) << 4) + RW(lin_of_ptr);
}

static void dig_start(uint32_t rate, uint32_t format)
{
    if (!dig_stream)
        return;
    SDL_LockAudioStream(dig_stream);
    dig_buf[0] = far_lin(SND_LIN + DIG_DST + 0);
    dig_buf[1] = far_lin(SND_LIN + DIG_DST + 4);
    dig_half = dig_buf[1] > dig_buf[0] ? dig_buf[1] - dig_buf[0] : 0;
    dig_pos = 0;
    dig_active = 0;
    WW(SND_LIN + DIG_DST + 8, 0);
    SDL_AudioSpec spec = {(format & 1) ? SDL_AUDIO_S16LE : SDL_AUDIO_U8, (format & 2) ? 2 : 1, (int)rate};
    if (spec.format != dig_spec.format || spec.channels != dig_spec.channels || spec.freq != dig_spec.freq) {
        if (wav_started)
            WARN("audio format changed during --wav recording; the file keeps the first format");
        else
            wav_set_format(wav_out, spec.freq, spec.channels, SDL_AUDIO_BITSIZE(spec.format));
        dig_spec = spec;
        SDL_SetAudioStreamFormat(dig_stream, &spec, NULL);
    }
    dig_playing = true;
    SDL_UnlockAudioStream(dig_stream);
    INFO("digital audio: %u Hz, %d bit, %s, half buffer %u bytes", rate, (format & 1) ? 16 : 8,
         (format & 2) ? "stereo" : "mono", dig_half);
}

static void dig_stop(void)
{
    if (!dig_stream)
        return;
    SDL_LockAudioStream(dig_stream);
    dig_playing = false;
    WW(SND_LIN + DIG_DST + 8, 0xFFFF);
    SDL_UnlockAudioStream(dig_stream);
}

/* MDI_MIDI_XMIT: CX complete messages, packed at DST + 0x100. */
static void mdi_xmit(unsigned count)
{
    uint32_t p = SND_LIN + MDI_DST + 0x100;
    uint32_t end = p + 512;
    while (count-- && p < end) {
        uint8_t st = RB(p);
        if (st == 0xF0 || st == 0xF7) {
            /* SysEx: variable-length size, then data */
            uint32_t len = 0;
            uint32_t q = p + 1;
            uint8_t b;
            do {
                b = RB(q++);
                len = (len << 7) | (b & 0x7F);
            } while ((b & 0x80) && q < end);
            uint8_t buf[256];
            int n = 0;
            if (st == 0xF0)
                buf[n++] = 0xF0;
            for (uint32_t i = 0; i < len && n < (int)sizeof buf; i++)
                buf[n++] = RB(q + i);
            music_message(buf, n);
            p = q + len;
            continue;
        }
        uint8_t kind = st & 0xF0;
        int len = (kind == 0xC0 || kind == 0xD0) ? 2 : 3;
        uint8_t msg[3] = {st, RB(p + 1), len == 3 ? RB(p + 2) : 0};
        music_message(msg, len);
        p += (uint32_t)len;
    }
}

/* Find the loaded driver with this number by walking the int 66h chain. */
static uint16_t driver_segment(uint16_t num, bool *is_dig)
{
    uint32_t v = rm_vector_get(0x66);
    for (int depth = 0; depth < 8 && v; depth++) {
        uint16_t seg = (uint16_t)(v >> 16);
        uint32_t hdr = (uint32_t)seg << 4;
        if (memcmp(MEM + hdr, "AIL3", 4) != 0)
            break;
        if (RW(hdr + HDR_DRIVER_NUM) == num) {
            *is_dig = !memcmp(MEM + hdr + 4, "DIG", 3);
            return seg;
        }
        v = RD(hdr + HDR_PREV_ISR);       /* offset word, then segment word */
    }
    return 0;
}

/* The recompiled driver whose file is loaded at seg, or NULL. AIL fills
 * in header fields before the first call; the rest is still the file as
 * read from disk. */
#define DRV_BODY 0x130

static const RmDriver *recompiled_driver(uint16_t seg)
{
    const uint8_t *img = MEM + ((uint32_t)seg << 4);
    for (unsigned k = 0; k < game->driver_count; k++) {
        const RmDriver *d = game->drivers[k];
        if (d->size > DRV_BODY && !memcmp(img + DRV_BODY, d->image + DRV_BODY, d->size - DRV_BODY))
            return d;
    }
    return NULL;
}

/* Decided once per music driver, at its first call */
static uint16_t mdi_seg;
static const RmDriver *mdi_fm;

static const RmDriver *fm_driver(uint16_t seg)
{
    if (seg == mdi_seg)
        return mdi_fm;
    mdi_seg = seg;
    mdi_fm = NULL;
    if (opt_music == MUSIC_GM || opt_music == MUSIC_OFF || opt_music == MUSIC_DS)
        return NULL;
    mdi_fm = recompiled_driver(seg);
    if (mdi_fm)
        INFO("music: running the recompiled %s", mdi_fm->file);
    else if (opt_music == MUSIC_FM)
        WARN("--music fm: DRIVERS\\MDI.INI does not name one of the FM drivers "
             "recompiled into this build, using General MIDI");
    return mdi_fm;
}

void sound_int66(Regs *r)
{
    uint16_t fn = R_AX(r);
    bool dig = false;
    uint16_t seg = driver_segment(R_BX(r), &dig);
    if (!seg) {
        WARN("int 66h function %04x for unknown driver %d", fn, R_BX(r));
        set_ax(r, 0);
        return;
    }
    uint32_t hdr = (uint32_t)seg << 4;
    uint16_t ret = 0xFFFF;
    DEBUG("%s driver %d (%s): function %04x cx=%04x dx=%04x", dig ? "DIG" : "MDI", R_BX(r),
          (char *)MEM + hdr + HDR_NAME, fn, R_CX(r), R_DX(r));
    if (!dig) {
        const RmDriver *fm = fm_driver(seg);
        if (fm) {
            rm_driver_call(fm, seg, r);
            return;
        }
    }
    switch (fn) {
    case DRV_INIT:
        WW(hdr + HDR_SERVICE_RATE, 0xFFFF);       /* no periodic service needed */
        if (!dig) {
            uint32_t d = SND_LIN + MDI_DDT;
            memset(MEM + d, 0, 0x10);
            WW(d + 0x8, 0xFFFF);                  /* voices: no limit */
            WW(d + 0xA, 16);                      /* melodic channels 1-16 */
            WW(d + 0xC, 1);
            WW(d + 0xE, 10);                      /* percussion on channel 10 */
            music_reset();
        }
        ret = 1;
        break;
    case DRV_GET_INFO:
        set_ax(r, dig ? DIG_DDT : MDI_DDT);
        set_dx(r, SND_SEG);
        set_bx(r, dig ? DIG_DST : MDI_DST);
        set_cx(r, SND_SEG);
        return;
    case DRV_SERVE:
    case DRV_VERIFY_IO:
    case DRV_INIT_DEV:
        ret = 1;
        break;
    case DRV_SHUTDOWN_DEV:
        if (dig)
            dig_stop();
        else
            music_reset();
        ret = 1;
        break;
    case DIG_HW_VOLUME:
        ret = 1;
        break;
    case DIG_START_P_CMD:
        dig_start(R_CX(r), R_DX(r));
        ret = 1;
        break;
    case DIG_STOP_P_REQ:
        dig_stop();
        ret = 1;
        break;
    case MDI_MIDI_XMIT:
        if (opt_music != MUSIC_OFF)
            mdi_xmit(R_CX(r));
        ret = 1;
        break;
    default:
        break;                                    /* not supported: 0xFFFF */
    }
    set_ax(r, ret);
}
