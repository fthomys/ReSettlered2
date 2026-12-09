/* The Yamaha OPL2/OPL3 FM chip that the recompiled Miles FM drivers
 * program through I/O ports, synthesized with Nuked OPL3.
 *
 * Ports: 388h-38Bh (AdLib and OPL3 cards), 220h-223h (Sound Blaster Pro
 * and 16, both register sets) and 228h-229h (the Sound Blaster's OPL2
 * compatible pair). Even offsets select a register, odd ones write it;
 * offsets 2 and 3 address the second register set of the OPL3.
 *
 * Detection only needs the two timers: the driver starts timer 1, polls
 * the status port and expects the overflow flags. Their clock is host time
 * plus one microsecond per status read, which is roughly what a read
 * costs on the ISA bus, so the drivers' fixed polling loops see the timer
 * expire even when the host is faster than any 1995 PC. */
#include <SDL3/SDL.h>

#include "../third_party/nuked-opl3/opl3.h"
#include "host.h"
#include "rt.h"
#include "wav.h"

#define OPL_RATE 49716

static opl3_chip chip;
static SDL_AudioStream *stream;
static Wav *wav;
static bool opened, failed;

static uint16_t reg;
static uint8_t timer_val[2];
static uint8_t timer_ctrl;
static uint8_t timer_flags;
static uint64_t timer_start[2];
static uint64_t reads;

static uint64_t opl_clock(void)
{
    return host_time_us() + reads;
}

/* SDL audio thread, stream locked */
static void SDLCALL render(void *user, SDL_AudioStream *s, int need, int total)
{
    (void)user;
    (void)total;
    int16_t buf[512 * 2];
    while (need > 0) {
        int frames = need / 4;
        if (frames > 512)
            frames = 512;
        if (frames == 0)
            frames = 1;
        OPL3_GenerateStream(&chip, buf, (uint32_t)frames);
        SDL_PutAudioStreamData(s, buf, frames * 4);
        wav_write(wav, buf, (size_t)frames * 4);
        need -= frames * 4;
    }
}

static bool opl_open(void)
{
    if (opened || failed)
        return opened;
    OPL3_Reset(&chip, OPL_RATE);
    SDL_AudioSpec spec = {SDL_AUDIO_S16LE, 2, OPL_RATE};
    stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, render, NULL);
    if (!stream) {
        WARN("cannot open audio for FM music: %s", SDL_GetError());
        failed = true;
        return false;
    }
    wav = wav_open_music(OPL_RATE, 2);
    SDL_ResumeAudioStreamDevice(stream);
    opened = true;
    INFO("music: OPL3 FM synthesis");
    return true;
}

void opl_shutdown(void)
{
    if (!stream)
        return;
    SDL_LockAudioStream(stream);
    wav_close(wav);
    wav = NULL;
    SDL_UnlockAudioStream(stream);
}

/* 0-3 for an OPL port (see the top of the file), -1 for any other */
static int opl_offset(uint16_t port)
{
    if ((port >= 0x388 && port <= 0x38B) || (port >= 0x220 && port <= 0x223))
        return port & 3;
    if (port == 0x228 || port == 0x229)
        return port & 1;
    return -1;
}

static uint8_t status(void)
{
    uint64_t now = opl_clock();
    if ((timer_ctrl & 0x41) == 0x01 && now - timer_start[0] >= (256u - timer_val[0]) * 80u)
        timer_flags |= 0x40;
    if ((timer_ctrl & 0x22) == 0x02 && now - timer_start[1] >= (256u - timer_val[1]) * 320u)
        timer_flags |= 0x20;
    return timer_flags ? (uint8_t)(timer_flags | 0x80) : 0;
}

/* Register 4 of the first set: bit 7 clears the flags, bits 6/5 mask
 * timer 1/2, bits 0/1 run them. */
static void timer_control(uint8_t v)
{
    if (v & 0x80) {
        timer_flags = 0;
        return;
    }
    uint64_t now = opl_clock();
    if ((v & 0x01) && !(timer_ctrl & 0x01))
        timer_start[0] = now;
    if ((v & 0x02) && !(timer_ctrl & 0x02))
        timer_start[1] = now;
    timer_flags &= (uint8_t)~(v & 0x60);
    timer_ctrl = v;
}

bool opl_port_in(uint16_t port, uint8_t *v)
{
    int o = opl_offset(port);
    if (o < 0)
        return false;
    reads++;
    *v = o == 0 ? status() : 0xFF;
    return true;
}

bool opl_port_out(uint16_t port, uint8_t v)
{
    int o = opl_offset(port);
    if (o < 0)
        return false;
    if (!(o & 1)) {
        reg = (uint16_t)(v | (o & 2 ? 0x100 : 0));
        return true;
    }
    switch (reg) {
    case 0x02: timer_val[0] = v; return true;
    case 0x03: timer_val[1] = v; return true;
    case 0x04: timer_control(v); return true;
    default: break;
    }
    if (!opl_open())
        return true;
    SDL_LockAudioStream(stream);
    OPL3_WriteRegBuffered(&chip, reg, v);
    SDL_UnlockAudioStream(stream);
    return true;
}
