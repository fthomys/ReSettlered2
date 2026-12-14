/* VGA and VESA BIOS replacement.
 *
 * Video memory is the guest range at LFB_BASE. Games using the banked
 * window at A000h see the current bank copied in and out on every bank
 * switch; games using the VBE 2.0 linear framebuffer write there
 * directly. Frames are converted with the current palette and handed to
 * the platform layer at most once per display refresh. */
#include <stdlib.h>
#include <string.h>

#include "host.h"
#include "patchlist.h"
#include "rt.h"

typedef struct {
    uint16_t mode;
    int w, h, bpp;
} VbeMode;

/* Mode 0x107 has the size in video_custom_w/h, which may change while
 * the game runs (--res, the resolution menu). The version config makes the
 * game's own mode-to-size table read the same two variables. */
#define CUSTOM_MODE 0x107
uint32_t video_custom_w = 1280, video_custom_h = 1024;
int video_dynamic_default = 1;

static VbeMode vbe_modes[] = {
    {0x100, 640, 400, 8},
    {0x101, 640, 480, 8},
    {0x103, 800, 600, 8},
    {0x105, 1024, 768, 8},
    {0x107, 1280, 1024, 8},
};
#define NUM_VBE_MODES (sizeof vbe_modes / sizeof vbe_modes[0])

static const VbeMode *vbe_find(uint16_t mode)
{
    for (unsigned i = 0; i < NUM_VBE_MODES; i++) {
        VbeMode *m = &vbe_modes[i];
        if (m->mode != mode)
            continue;
        if (mode == CUSTOM_MODE) {
            m->w = (int)video_custom_w;
            m->h = (int)video_custom_h;
        }
        return m;
    }
    return NULL;
}

/* real-mode addresses inside ROM_BASE for the VBE info block pointers */
#define ROM_SEG       (ROM_BASE >> 4)
#define ROM_OEM       0x0000
#define ROM_VENDOR    0x0020
#define ROM_PRODUCT   0x0040
#define ROM_REV       0x0060
#define ROM_MODES     0x0080
#define ROM_WINFUNC   0x0F00

static uint16_t cur_mode = 3;
static int scr_w = 80, scr_h = 25, scr_pitch;
static bool graphics, lfb_mode;
static uint32_t bank;
static uint32_t display_start;

static uint8_t dac[256][3];        /* 6-bit values */
static uint8_t dac_write_idx, dac_read_idx, dac_comp, dac_read_comp;
static uint32_t pal32[256];
static uint32_t pal_gen = 1;
static bool map_cache_valid;
static uint64_t last_present;

static void pal_update(int i)
{
    uint32_t r = dac[i][0], g = dac[i][1], b = dac[i][2];
    r = (r << 2) | (r >> 4);
    g = (g << 2) | (g >> 4);
    b = (b << 2) | (b >> 4);
    uint32_t c = 0xFF000000u | (r << 16) | (g << 8) | b;
    if (pal32[i] != c) {
        pal32[i] = c;
        pal_gen++;
    }
}

static uint64_t last_banked_frame;
static uint64_t last_marked_frame;  /* last video_frame_end() from a patch */

static struct {
    int x, y, w, h;
    float dx, dy;
    uint32_t pixels;            /* the map's own picture, guest address */
    int pitch;
} shift;

static VideoMapLayer map_layer;
static void (*custom_mode_cb)(void);

void video_set_custom_mode_cb(void (*cb)(void))
{
    custom_mode_cb = cb;
}

void video_frame_shift(int x, int y, int w, int h, float dx, float dy, uint32_t pixels, int pitch)
{
    shift.x = x;
    shift.y = y;
    shift.w = w;
    shift.h = h;
    shift.dx = dx;
    shift.dy = dy;
    shift.pixels = pixels;
    shift.pitch = pitch;
}

void video_frame_map(const VideoMapLayer *layer)
{
    if (!layer || !layer->pixels || layer->w <= 0 || layer->h <= 0 ||
        layer->map_w <= 0 || layer->map_h <= 0) {
        map_layer.pixels = 0;
        return;
    }
    map_layer = *layer;
}

void video_set_panel_tile(uint32_t pixels, int w, int h)
{
    if (!pixels || w <= 0 || h <= 0 || w > 256 || h > 256)
        return;
    size_t n = (size_t)w * (size_t)h;
    uint32_t *argb = malloc(n * sizeof *argb);
    if (!argb)
        return;
    const uint8_t *src = MEM + pixels;
    for (size_t i = 0; i < n; i++)
        argb[i] = pal32[src[i]];
    overlay_set_panel_tile(argb, w, h);
    free(argb);
}

/* 1 where the screen shows the map's picture, 0 where something is drawn
 * over it; returns how many are 0 */
static size_t compare(const uint8_t *screen, const uint8_t *map, int map_pitch, uint8_t *mask)
{
    size_t over = 0;
    for (int j = 0; j < shift.h; j++) {
        const uint8_t *s = screen + (size_t)(shift.y + j) * scr_pitch + shift.x;
        const uint8_t *m = map + (size_t)j * map_pitch;
        uint8_t *d = mask + (size_t)j * shift.w;
        for (int i = 0; i < shift.w; i++)
            over += !(d[i] = s[i] == m[i]);
    }
    return over;
}

/* Hands the shift on with a mask of the rectangle, so what lies over the
 * map (the frame's corners, the toolbar, windows, the pointer) stays where
 * it is. Only where a game pixel covers more than one of the display's:
 * at one to one the shift would not be seen and costs a few milliseconds
 * a frame. The game may copy a freshly drawn map to the screen only in the
 * next frame, while scrolling every frame: then the screen matches the
 * last frame's map, and that frame's shift goes with it. */
static void hand_on_shift(const uint8_t *screen)
{
    static uint8_t *mask, *last_map;
    static size_t size;
    static float last_dx, last_dy;
    static int last_w, last_h;
    static bool last_ok;
    bool on = (shift.dx != 0 || shift.dy != 0) && shift.pixels && shift.w > 0 && shift.h > 0 &&
              shift.x >= 0 && shift.y >= 0 && shift.x + shift.w <= (int)scr_w &&
              shift.y + shift.h <= (int)scr_h && platform_shift_useful();
    size_t n = on ? (size_t)shift.w * shift.h : 0;
    if (on && size < n) {
        free(mask);
        free(last_map);
        mask = malloc(n);
        last_map = malloc(n);
        size = mask && last_map ? n : 0;
        last_ok = false;
    }
    if (!on || !size) {
        platform_frame_shift(0, 0, 0, 0, 0, 0, NULL);
        last_ok = false;
        return;
    }
    const uint8_t *map = MEM + shift.pixels;
    if (compare(screen, map, shift.pitch, mask) <= n / 4)
        platform_frame_shift(shift.x, shift.y, shift.w, shift.h, shift.dx, shift.dy, mask);
    else if (last_ok && last_w == shift.w && last_h == shift.h &&
             compare(screen, last_map, shift.w, mask) <= n / 4)
        platform_frame_shift(shift.x, shift.y, shift.w, shift.h, last_dx, last_dy, mask);
    else
        platform_frame_shift(0, 0, 0, 0, 0, 0, NULL);
    for (int j = 0; j < shift.h; j++)
        memcpy(last_map + (size_t)j * shift.w, map + (size_t)j * shift.pitch, (size_t)shift.w);
    last_dx = shift.dx;
    last_dy = shift.dy;
    last_w = shift.w;
    last_h = shift.h;
    last_ok = true;
}

/* Converts the high-resolution map buffer directly into the platform's
 * staging buffer when its 8-bit pixels or palette changed, and computes the
 * UI transparency mask (1 where screen == key and outside every exclusion
 * rectangle, 0 where UI covers the map). Unchanged frames skip palette
 * conversion and GPU texture upload while still refreshing the crop rect
 * and UI mask. Returns true when handed on. */
static bool hand_on_map(const uint8_t *screen)
{
    static uint8_t *last_idx;
    static size_t last_idx_cap;
    static int last_mw, last_mh;
    static uint32_t last_pal_gen;
    static uint8_t *mask;
    static size_t mask_cap;
    static bool last_remap_on;
    static uint8_t last_remap[256];

    if (!map_layer.pixels || map_layer.x < 0 || map_layer.y < 0 ||
        map_layer.x + map_layer.w > scr_w || map_layer.y + map_layer.h > scr_h) {
        map_cache_valid = false;
        platform_frame_map(NULL);
        return false;
    }
    int mw = map_layer.map_w, mh = map_layer.map_h;
    size_t mn = (size_t)mw * (size_t)mh;
    size_t un = (size_t)map_layer.w * (size_t)map_layer.h;
    if (last_idx_cap < mn) {
        free(last_idx);
        last_idx = malloc(mn);
        last_idx_cap = last_idx ? mn : 0;
        map_cache_valid = false;
    }
    if (mask_cap < un) {
        free(mask);
        mask = malloc(un);
        mask_cap = mask ? un : 0;
    }
    if (!last_idx || !mask) {
        map_cache_valid = false;
        platform_frame_map(NULL);
        return false;
    }
    const uint8_t *src = MEM + map_layer.pixels;
    bool remap_changed = map_layer.remap_on != last_remap_on ||
                         (map_layer.remap_on && memcmp(map_layer.remap, last_remap, 256) != 0);
    bool dirty = !map_cache_valid || last_mw != mw || last_mh != mh || last_pal_gen != pal_gen ||
                 remap_changed;
    if (!dirty) {
        if (map_layer.pitch == mw) {
            dirty = memcmp(src, last_idx, mn) != 0;
        } else {
            for (int j = 0; j < mh; j++) {
                if (memcmp(src + (size_t)j * map_layer.pitch,
                           last_idx + (size_t)j * mw, (size_t)mw) != 0) {
                    dirty = true;
                    break;
                }
            }
        }
    }
    if (dirty) {
        uint32_t *dst = platform_map_begin(mw, mh);
        if (!dst) {
            map_cache_valid = false;
            platform_frame_map(NULL);
            return false;
        }
        for (int j = 0; j < mh; j++) {
            const uint8_t *s = src + (size_t)j * map_layer.pitch;
            memcpy(last_idx + (size_t)j * mw, s, (size_t)mw);
            uint32_t *d = dst + (size_t)j * mw;
            if (map_layer.remap_on)
                for (int i = 0; i < mw; i++)
                    d[i] = pal32[map_layer.remap[s[i]]];
            else
                for (int i = 0; i < mw; i++)
                    d[i] = pal32[s[i]];
        }
        last_remap_on = map_layer.remap_on;
        memcpy(last_remap, map_layer.remap, 256);
        last_mw = mw;
        last_mh = mh;
        last_pal_gen = pal_gen;
        map_cache_valid = true;
    }
    uint8_t key = map_layer.key;
    for (int j = 0; j < map_layer.h; j++) {
        const uint8_t *s = screen + (size_t)(map_layer.y + j) * scr_pitch + map_layer.x;
        uint8_t *d = mask + (size_t)j * map_layer.w;
        for (int i = 0; i < map_layer.w; i++)
            d[i] = s[i] == key;
    }
    for (int e = 0; e < map_layer.nexcl; e++) {
        int ex0 = map_layer.excl[e][0] - map_layer.x;
        int ey0 = map_layer.excl[e][1] - map_layer.y;
        int ex1 = ex0 + map_layer.excl[e][2];
        int ey1 = ey0 + map_layer.excl[e][3];
        if (ex0 < 0) ex0 = 0;
        if (ey0 < 0) ey0 = 0;
        if (ex1 > map_layer.w) ex1 = map_layer.w;
        if (ey1 > map_layer.h) ey1 = map_layer.h;
        for (int j = ey0; j < ey1; j++)
            memset(mask + (size_t)j * map_layer.w + ex0, 0, (size_t)(ex1 - ex0));
    }
    PlatformMapLayer pm = {
        .x = map_layer.x, .y = map_layer.y, .w = map_layer.w, .h = map_layer.h,
        .map_w = mw, .map_h = mh,
        .src_x = map_layer.src_x, .src_y = map_layer.src_y,
        .src_w = map_layer.src_w, .src_h = map_layer.src_h,
        .pixels_dirty = dirty,
        .alpha_mask = mask,
    };
    platform_frame_map(&pm);
    platform_frame_shift(0, 0, 0, 0, 0, 0, NULL);
    return true;
}

static void submit_current(void)
{
    const uint8_t *src = cur_mode == 0x13 ? MEM + VGA_WINDOW : MEM + LFB_BASE + display_start;
    if (!hand_on_map(src))
        hand_on_shift(src);
    shift.dx = shift.dy = 0;
    platform_submit_frame(src, scr_w, scr_h, scr_pitch, pal32);
}

static uint64_t frame_started;     /* when the wait after the last frame ended */
static uint64_t frame_cost = 4000; /* running average of a frame's work and colours, us */

/* Whether the game draws in step with the display: the comfort patch
 * P_DISPLAY_PACE, read once a second like its limit; off, the game keeps
 * its steady 60 beside the display as it did before. */
static bool paced = true;

/* The shortest time between two frames. The patch's limit (max_fps) names
 * a rate; 0, the default, follows the display, and then the wait for the present
 * below sets the pace, so the interval is a little shorter than the
 * display's period and only keeps a display without vsync in bounds.
 * Headless runs and an unknown rate get 60. The game's speed does not
 * depend on it (docs/game-notes.md, "Game loop and speed").
 *
 * A frame that takes longer than the display's period would be shown for
 * one period now and two the next, which judders worse than a steady lower
 * rate: the interval then covers two (or three, four) periods, chosen from
 * the frames' average cost with some room to spare. */
static uint64_t frame_interval(void)
{
    static uint64_t checked;
    static int setting;
    uint64_t now = host_time_us();
    if (!checked || now - checked > 1000000) {
        paced = patch_on(P_DISPLAY_PACE) && !opt_headless;
        setting = patch_get(P_MAX_FPS);
        checked = now;
    }
    if (!paced)
        return 16667;
    int hz = setting;
    bool follow = hz <= 0;
    if (follow)
        hz = opt_headless ? 60 : platform_display_hz();
    if (hz < 30)
        hz = 60;
    if (hz > 360)
        hz = 360;
    uint64_t period = 1000000u / (unsigned)hz;
    if (!follow || opt_headless)
        return period;
    /* slower as soon as a frame needs more than 80% of its time, faster
     * only once it would need less than 60% at the faster pace, so the
     * rate does not flip back and forth */
    static uint64_t periods = 1;
    while (periods < 4 && frame_cost * 5 > periods * period * 4)
        periods++;
    while (periods > 1 && frame_cost * 5 < (periods - 1) * period * 3)
        periods--;
    return periods * period - period / 10;
}

/* Presents the finished frame, then holds the game until the main thread
 * has taken it and the interval has passed: the game draws in step with
 * the display instead of beside it, where a frame now and then came twice
 * or not at all. It renders as fast as the CPU allows otherwise.
 * Interrupts keep being serviced while waiting. */
static void banked_frame_done(void)
{
    uint64_t now = host_time_us();
    int taken_before = platform_frames_taken();
    submit_current();
    uint64_t converted = host_time_us();
    if (frame_started)
        stats_game_frame(now - frame_started, converted - now);
    if (frame_started && converted - frame_started < 100000)
        frame_cost = (frame_cost * 15 + (converted - frame_started)) / 16;
    last_present = now;
    uint64_t deadline = last_banked_frame + frame_interval();
    /* a hidden or minimized window may present nothing for a while */
    uint64_t give_up = now + 100000;
    last_banked_frame = now > deadline ? now : deadline;
    for (;;) {
        now = host_time_us();
        bool taken = !paced || platform_frames_taken() != taken_before || now >= give_up;
        if (now >= deadline && taken)
            break;
        if (rt_irq_pending)
            rt_service_irq();
        if (now < deadline) {
            uint64_t left = deadline - now;
            host_sleep_us(left > 500 ? 500 : left);
        } else {
            /* woken the moment the picture is taken: at 240 Hz a frame has
             * about 4 ms, and polling would lose part of it */
            platform_wait_taken(taken_before, 1);
        }
    }
    frame_started = host_time_us();
    if (opt_headless)
        stats_headless_tick();
}

static void bank_switch(uint32_t nb)
{
    if (nb == bank)
        return;
    uint32_t old = LFB_BASE + bank * 0x10000;
    uint32_t neu = LFB_BASE + nb * 0x10000;
    if (old + 0x10000 <= LFB_BASE + VRAM_SIZE)
        memcpy(MEM + old, MEM + VGA_WINDOW, 0x10000);
    if (neu + 0x10000 <= LFB_BASE + VRAM_SIZE)
        memcpy(MEM + VGA_WINDOW, MEM + neu, 0x10000);
    /* Without a patch marking frames, going back to bank 0 is taken as
     * the end of one: a full-screen upload runs from the top bank by
     * bank. Games that only upload changed rectangles return to bank 0
     * several times per frame, and each return here showed a half-drawn
     * frame and waited up to 16 ms, so a patch that knows the real end
     * calls video_frame_end() instead. */
    bool marked = last_marked_frame && host_time_us() - last_marked_frame < 250000;
    bool frame_end = nb == 0 && bank != 0 && graphics && cur_mode != 0x13 && !marked;
    bank = nb;
    if (frame_end)
        banked_frame_done();
}

void video_frame_end(void)
{
    if (!graphics || lfb_mode || cur_mode == 0x13)
        return;
    last_marked_frame = host_time_us();
    /* the current bank lives in the window until the next switch */
    if (LFB_BASE + bank * 0x10000 + 0x10000 <= LFB_BASE + VRAM_SIZE)
        memcpy(MEM + LFB_BASE + bank * 0x10000, MEM + VGA_WINDOW, 0x10000);
    banked_frame_done();
}

void video_init(void)
{
    mem_commit(LFB_BASE, VRAM_SIZE);
    for (int i = 0; i < 256; i++) {
        dac[i][0] = dac[i][1] = dac[i][2] = (uint8_t)(i >> 2);
        pal_update(i);
    }
    /* ROM strings and mode list referenced by the VBE info block */
    uint32_t rom = ROM_BASE;
    strcpy((char *)MEM + rom + ROM_OEM, "ReSettlered II VBE");
    strcpy((char *)MEM + rom + ROM_VENDOR, "ReSettlered II");
    strcpy((char *)MEM + rom + ROM_PRODUCT, "native framebuffer");
    strcpy((char *)MEM + rom + ROM_REV, "1.0");
    for (unsigned i = 0; i < NUM_VBE_MODES; i++)
        WW(rom + ROM_MODES + 2 * i, vbe_modes[i].mode);
    WW(rom + ROM_MODES + 2 * NUM_VBE_MODES, 0xFFFF);
    WB(BDA_BASE + 0x49, 3);
    WW(BDA_BASE + 0x4A, 80);
}

static void set_mode(uint16_t mode, bool clear)
{
    cur_mode = mode & 0x1FF;
    lfb_mode = (mode & 0x4000) != 0;
    bank = 0;
    display_start = 0;
    if (cur_mode == 0x13) {
        graphics = true;
        scr_w = 320; scr_h = 200; scr_pitch = 320;
    } else if (cur_mode < 0x100) {
        graphics = false;
        scr_w = 80; scr_h = 25; scr_pitch = 160;
    } else {
        const VbeMode *m = vbe_find(cur_mode);
        graphics = m != NULL;
        if (m) {
            scr_w = m->w;
            scr_h = m->h;
            scr_pitch = scr_w;
        }
    }
    if (clear) {
        memset(MEM + LFB_BASE, 0, VRAM_SIZE);
        memset(MEM + VGA_WINDOW, 0, 0x10000);
    }
    WB(BDA_BASE + 0x49, (uint8_t)(cur_mode < 0x100 ? cur_mode : 0x13));
    map_layer.pixels = 0;
    map_cache_valid = false;
    platform_frame_map(NULL);
    INFO("video mode %#x: %dx%d%s%s", cur_mode, scr_w, scr_h, graphics ? "" : " (text)",
         lfb_mode ? " linear" : "");
    char title[96];
    snprintf(title, sizeof title, "Die Siedler II (%dx%d) - ReSettlered II", scr_w, scr_h);
    platform_set_title(title);
}

int video_width(void) { return graphics ? scr_w : 640; }
int video_height(void) { return graphics ? scr_h : 480; }

/* Called from the guest thread at interrupt-check points. */
void video_frame_tick(void)
{
    uint64_t now = host_time_us();
    if (now - last_present < 16000)
        return;
    /* banked games present at their own frame boundaries; the last one
     * may lie ahead (banked_frame_done sets the next deadline and serves
     * the timer while it waits), and the unsigned difference would wrap */
    if (now < last_banked_frame || now - last_banked_frame < 100000)
        return;
    last_present = now;
    if (!graphics)
        return;
    const uint8_t *src;
    if (cur_mode == 0x13) {
        src = MEM + VGA_WINDOW;
    } else {
        if (!lfb_mode)
            memcpy(MEM + LFB_BASE + bank * 0x10000, MEM + VGA_WINDOW, 0x10000);
        src = MEM + LFB_BASE + display_start;
    }
    /* a picture between the game's own frames (menus, loading, a new video
     * mode) has no map shift; the last frame's would land on it */
    platform_frame_shift(0, 0, 0, 0, 0, 0, NULL);
    if (!map_layer.pixels)
        platform_frame_map(NULL);
    platform_submit_frame(src, scr_w, scr_h, scr_pitch, pal32);
}

/* Vertical retrace is derived from the host clock at 70 Hz for mode 13h
 * and 60 Hz for VESA modes, so busy-wait loops on port 3DAh keep their
 * original pacing. */
static uint8_t input_status(void)
{
    uint64_t now = host_time_us();
    uint64_t period = cur_mode == 0x13 ? 14286 : 16667;
    uint64_t phase = now % period;
    bool vr = phase < 1200;
    bool de = vr || ((now / 32) & 1);
    return (uint8_t)((vr ? 8 : 0) | (de ? 1 : 0));
}

uint8_t video_port_in(uint16_t port)
{
    switch (port) {
    case 0x3DA: case 0x3BA:
        return input_status();
    case 0x3C7:
        return 0;
    case 0x3C8:
        return dac_write_idx;
    case 0x3C9: {
        uint8_t v = dac[dac_read_idx][dac_read_comp];
        if (++dac_read_comp == 3) {
            dac_read_comp = 0;
            dac_read_idx++;
        }
        return v;
    }
    case 0x3CC:
        return 0xE3;
    default:
        return 0;
    }
}

void video_port_out(uint16_t port, uint8_t v)
{
    switch (port) {
    case 0x3C7:
        dac_read_idx = v;
        dac_read_comp = 0;
        break;
    case 0x3C8:
        dac_write_idx = v;
        dac_comp = 0;
        break;
    case 0x3C9:
        dac[dac_write_idx][dac_comp] = v & 0x3F;
        if (++dac_comp == 3) {
            pal_update(dac_write_idx);
            dac_comp = 0;
            dac_write_idx++;
        }
        break;
    default:
        break;                      /* sequencer, CRTC, attribute writes */
    }
}

/* VBE window function called through DPMI 0301h or the far pointer in
 * the mode info: BH = 0 set, BL = window, DX = position in 64 KiB units. */
void video_vbe_window_fn(void)
{
    if (BH == 0)
        bank_switch(DX);
    else
        DX = (uint16_t)bank;
}

static void vbe_info(Regs *r)
{
    uint32_t p = regs_lin(r, r->es, r->edi);
    bool vbe2 = !memcmp(MEM + p, "VBE2", 4);
    memset(MEM + p, 0, vbe2 ? 512 : 256);
    memcpy(MEM + p, "VESA", 4);
    WW(p + 0x04, 0x0200);
    WD(p + 0x06, (ROM_SEG << 16) | ROM_OEM);
    WD(p + 0x0A, 0);
    WD(p + 0x0E, (ROM_SEG << 16) | ROM_MODES);
    WW(p + 0x12, VRAM_SIZE >> 16);
    WW(p + 0x14, 0x0100);
    WD(p + 0x16, (ROM_SEG << 16) | ROM_VENDOR);
    WD(p + 0x1A, (ROM_SEG << 16) | ROM_PRODUCT);
    WD(p + 0x1E, (ROM_SEG << 16) | ROM_REV);
    set_ax(r, 0x004F);
}

static void vbe_mode_info(Regs *r)
{
    uint16_t mode = R_CX(r) & 0x1FF;
    if (mode == CUSTOM_MODE && custom_mode_cb)
        custom_mode_cb();
    const VbeMode *m = vbe_find(mode);
    if (!m) {
        set_ax(r, 0x014F);
        return;
    }
    uint32_t p = regs_lin(r, r->es, r->edi);
    memset(MEM + p, 0, 256);
    WW(p + 0x00, 0x009B);           /* supported, color, graphics, LFB */
    WB(p + 0x02, 0x07);
    WB(p + 0x03, 0x00);
    WW(p + 0x04, 64);
    WW(p + 0x06, 64);
    WW(p + 0x08, 0xA000);
    WD(p + 0x0C, (ROM_SEG << 16) | ROM_WINFUNC);
    WW(p + 0x10, (uint16_t)m->w);
    WW(p + 0x12, (uint16_t)m->w);
    WW(p + 0x14, (uint16_t)m->h);
    WB(p + 0x16, 8);
    WB(p + 0x17, 16);
    WB(p + 0x18, 1);
    WB(p + 0x19, (uint8_t)m->bpp);
    WB(p + 0x1A, 1);
    WB(p + 0x1B, 4);                /* packed pixel */
    WB(p + 0x1D, (uint8_t)(VRAM_SIZE / (m->w * m->h) - 1));
    WB(p + 0x1E, 1);
    WD(p + 0x28, LFB_BASE);
    set_ax(r, 0x004F);
}

void video_int10(Regs *r)
{
    uint16_t ax = R_AX(r);
    switch (R_AH(r)) {
    case 0x00:
        set_mode(R_AL(r) & 0x7F, !(R_AL(r) & 0x80));
        return;
    case 0x0F:
        set_al(r, (uint8_t)(cur_mode < 0x100 ? cur_mode : 0x13));
        set_ah(r, 80);
        r->ebx &= 0xFFFF00FFu;
        return;
    case 0x10:
        if (ax == 0x1010) {
            int i = R_BL(r);
            dac[i][0] = R_DH(r) & 0x3F;
            dac[i][1] = R_CH(r) & 0x3F;
            dac[i][2] = R_CL(r) & 0x3F;
            pal_update(i);
        } else if (ax == 0x1012 || ax == 0x1017) {
            uint32_t p = regs_lin(r, r->es, r->edx);
            for (int k = 0; k < R_CX(r); k++) {
                int i = (R_BX(r) + k) & 0xFF;
                for (int c = 0; c < 3; c++) {
                    if (ax == 0x1012)
                        dac[i][c] = RB(p + 3 * k + c) & 0x3F;
                    else
                        WB(p + 3 * k + c, dac[i][c]);
                }
                pal_update(i);
            }
        } else if (ax == 0x1015) {
            int i = R_BL(r);
            set_dx(r, (uint16_t)(dac[i][0] << 8));
            set_cx(r, (uint16_t)((dac[i][1] << 8) | dac[i][2]));
        }
        return;
    case 0x4F:
        break;
    default:
        DEBUG("int 10h ah=%02x ignored", R_AH(r));
        return;
    }
    DEBUG("VBE %04x bx=%04x cx=%04x dx=%04x", ax, R_BX(r), R_CX(r), R_DX(r));
    switch (R_AL(r)) {
    case 0x00:
        vbe_info(r);
        break;
    case 0x01:
        vbe_mode_info(r);
        break;
    case 0x02: {
        uint16_t m = R_BX(r);
        if ((m & 0x1FF) >= 0x100 && !vbe_find(m & 0x1FF)) {
            set_ax(r, 0x014F);
            break;
        }
        set_mode(m, !(m & 0x8000));
        set_ax(r, 0x004F);
        break;
    }
    case 0x03:
        set_bx(r, (uint16_t)(cur_mode | (lfb_mode ? 0x4000 : 0)));
        set_ax(r, 0x004F);
        break;
    case 0x05:
        if (R_BH(r) == 0)
            bank_switch(R_DX(r));
        else
            set_dx(r, (uint16_t)bank);
        set_ax(r, 0x004F);
        break;
    case 0x06:
        set_bx(r, (uint16_t)scr_pitch);
        set_cx(r, (uint16_t)scr_w);
        set_dx(r, (uint16_t)(VRAM_SIZE / (scr_pitch ? scr_pitch : 1)));
        set_ax(r, 0x004F);
        break;
    case 0x07:
        if (R_BL(r) == 0x00 || R_BL(r) == 0x80)
            display_start = R_DX(r) * (uint32_t)scr_pitch + R_CX(r);
        else {
            set_cx(r, (uint16_t)(display_start % (scr_pitch ? scr_pitch : 1)));
            set_dx(r, (uint16_t)(display_start / (scr_pitch ? scr_pitch : 1)));
        }
        set_ax(r, 0x004F);
        break;
    case 0x08:
        set_bx(r, 0x0600);          /* fixed 6-bit DAC */
        set_ax(r, 0x004F);
        break;
    case 0x09: {
        uint32_t p = regs_lin(r, r->es, r->edi);
        for (int k = 0; k < R_CX(r); k++) {
            int i = (R_DX(r) + k) & 0xFF;
            dac[i][2] = RB(p + 4 * k + 0) & 0x3F;
            dac[i][1] = RB(p + 4 * k + 1) & 0x3F;
            dac[i][0] = RB(p + 4 * k + 2) & 0x3F;
            pal_update(i);
        }
        set_ax(r, 0x004F);
        break;
    }
    default:
        DEBUG("VBE function %04x not supported", ax);
        set_ax(r, 0x014F);
        break;
    }
}
