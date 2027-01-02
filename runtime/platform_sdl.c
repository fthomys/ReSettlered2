/* SDL3 window, frame presentation and input capture (main thread). */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "host.h"
#include "icon.h"
#include "rt.h"
#include "ui.h"

bool png_write(const char *path, const uint32_t *argb, int w, int h);

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *texture;
static int tex_w, tex_h;

/* Frame handoff from the guest thread: converted pixels plus a flag. */
static SDL_Mutex *frame_lock;
static uint32_t *frame_pixels;
static int frame_w, frame_h;
static bool frame_new;
/* for the game's pacing (video.c): pictures the main thread has taken, and
 * the display's refresh rate at the last present */
static SDL_AtomicInt frames_taken, display_hz;
static SDL_Condition *frame_taken;  /* signalled under frame_lock when one is */

/* video_frame_shift: set by the guest for its next picture (next), handed
 * over with it under frame_lock (frame), and the one of the picture in the
 * texture (shown, main thread only) */
typedef struct {
    float x, y, w, h, dx, dy;
} Shift;
static Shift next_shift, frame_shift, shown_shift;
/* The map's pixels of the rectangle, transparent where something lies over
 * the map: the mask from video.c (guest thread), the layer made from it
 * with each picture (under frame_lock) and its texture (main thread). */
static uint8_t *next_mask;
static size_t next_mask_size;
static uint32_t *layer_pixels;
static size_t layer_size;
static bool layer_new;
static SDL_AtomicInt scale_pct;     /* display pixels per game pixel, in percent */
static SDL_Texture *layer_tex;
static int layer_w, layer_h;
/* High-resolution map layer (platform_frame_map): drawn behind the UI
 * texture while UI pixels inside the map viewport that match the sentinel
 * become transparent. Written by the guest thread under frame_lock, uploaded
 * and rendered by the main thread. */
typedef struct {
    bool active;
    int x, y, w, h;
    int map_w, map_h;
    float src_x, src_y, src_w, src_h;
} MapLayerState;
static MapLayerState next_map, frame_map, shown_map;
static uint32_t *next_map_px, *frame_map_px;
static size_t next_map_cap, frame_map_cap;
static int frame_map_w, frame_map_h;
static uint8_t *next_map_mask;
static size_t next_map_mask_cap;
static bool next_map_dirty;
static bool map_tex_new;
static SDL_Texture *map_tex;
static int map_tex_w, map_tex_h;
static bool tex_blend;

static char pending_title[96];
static bool title_new;
static int pending_fullscreen = -1;
static int pending_smooth = -1;

static int mouse_buttons;
static bool captured;            /* relative mode while right-dragging */
/* Relative motion arrives in fractions of a game pixel once SDL has scaled
 * it to the frame (a 2560 pixel wide screen showing 1280 pixels gives
 * halves). Rounding each event alone dropped them unevenly per axis, so
 * diagonal drags went in steps; the rest is carried to the next event. */
static float rel_rest_x, rel_rest_y;

int desktop_w, desktop_h;
/* Live window/display geometry updated on the main thread (or headless script) */
static SDL_AtomicInt live_out_w, live_out_h;
static SDL_AtomicInt live_disp_w, live_disp_h;
static SDL_AtomicInt live_scale_pct;

/* A display mode's size in pixels. SDL gives it in the system's units,
 * which on macOS and Wayland are larger than a pixel on a scaled desktop:
 * 1920x1080 at 115% is a mode of 1670x939. */
static void mode_pixels(const SDL_DisplayMode *dm, int *w, int *h)
{
    float d = dm->pixel_density > 0 ? dm->pixel_density : 1.0f;
    *w = (int)SDL_lroundf(dm->w * d);
    *h = (int)SDL_lroundf(dm->h * d);
}

static void refresh_window_metrics(void)
{
    if (!window || !renderer)
        return;
    int ow = 0, oh = 0;
    /* SDL_GetRenderOutputSize ignores SDL_SetRenderLogicalPresentation so a
     * 640x480 letterboxed menu still reports the true window pixel size. */
    if (!SDL_GetRenderOutputSize(renderer, &ow, &oh) || ow <= 0 || oh <= 0)
        SDL_GetWindowSizeInPixels(window, &ow, &oh);
    if (ow > 0 && oh > 0) {
        SDL_SetAtomicInt(&live_out_w, ow);
        SDL_SetAtomicInt(&live_out_h, oh);
    }
    float ds = SDL_GetWindowDisplayScale(window);
    float pd = SDL_GetWindowPixelDensity(window);
    float best = ds > pd ? ds : pd;
    int sp = best > 1.0f ? (int)SDL_lroundf(best * 100.0f) : 100;
    SDL_SetAtomicInt(&live_scale_pct, sp);

    SDL_DisplayID did = SDL_GetDisplayForWindow(window);
    if (!did)
        did = SDL_GetPrimaryDisplay();
    const SDL_DisplayMode *dm = did ? SDL_GetDesktopDisplayMode(did) : NULL;
    if (dm && dm->w > 0 && dm->h > 0) {
        int dw, dh;
        mode_pixels(dm, &dw, &dh);
        SDL_SetAtomicInt(&live_disp_w, dw);
        SDL_SetAtomicInt(&live_disp_h, dh);
    }
}

void platform_output_size(int *w, int *h)
{
    if (w) *w = SDL_GetAtomicInt(&live_out_w);
    if (h) *h = SDL_GetAtomicInt(&live_out_h);
}

void platform_display_size(int *w, int *h)
{
    if (w) *w = SDL_GetAtomicInt(&live_disp_w);
    if (h) *h = SDL_GetAtomicInt(&live_disp_h);
}

int platform_display_scale_pct(void)
{
    int sp = SDL_GetAtomicInt(&live_scale_pct);
    return sp >= 100 ? sp : 100;
}

/* The R of the ReSettlered II logo (runtime/icon.h). The other sizes go
 * along, so title bar, task bar and switcher each get a sharp one; on
 * Wayland the compositor needs the icon protocol for this (KDE has it).
 * The launcher window gets the same. */
void platform_set_icon(SDL_Window *w)
{
    SDL_Surface *icon = NULL;
    for (int i = 0; i < icon_count; i++) {
        const IconImage *im = &icon_images[i];
        SDL_Surface *s = SDL_CreateSurfaceFrom(im->w, im->h, SDL_PIXELFORMAT_RGBA32,
                                               (void *)im->rgba, im->w * 4);
        if (!s)
            continue;
        if (!icon) {
            icon = s;
            continue;
        }
        SDL_AddSurfaceAlternateImage(icon, s);
        SDL_DestroySurface(s);
    }
    if (icon && !SDL_SetWindowIcon(w, icon))
        INFO("no window icon: %s", SDL_GetError());
    SDL_DestroySurface(icon);
}

/* A phone app in the background holds the game still. SDL reports this
 * to watchers at once, from the system's thread; through the event queue
 * it would come only once the app is back. */
static bool SDLCALL app_events(void *data, SDL_Event *e)
{
    (void)data;
    if (e->type == SDL_EVENT_WILL_ENTER_BACKGROUND)
        rt_pause(RT_PAUSE_BACKGROUND, true);
    else if (e->type == SDL_EVENT_DID_ENTER_FOREGROUND)
        rt_pause(RT_PAUSE_BACKGROUND, false);
    return true;
}

void platform_init(void)
{
    frame_lock = SDL_CreateMutex();
    frame_taken = SDL_CreateCondition();
    if (opt_headless) {
        /* tests can pretend a screen size */
        const char *d = getenv("S2R_DESKTOP");
        if (d && sscanf(d, "%dx%d", &desktop_w, &desktop_h) != 2)
            desktop_w = desktop_h = 0;
        SDL_SetAtomicInt(&live_out_w, desktop_w);
        SDL_SetAtomicInt(&live_out_h, desktop_h);
        SDL_SetAtomicInt(&live_disp_w, desktop_w);
        SDL_SetAtomicInt(&live_disp_h, desktop_h);
        SDL_SetAtomicInt(&live_scale_pct, 100);
        return;
    }
    SDL_SetHint(SDL_HINT_APP_NAME, "ReSettlered II");
    /* the name of the desktop file (packaging/linux), so desktops find
     * the icon and group the windows */
    SDL_SetHint(SDL_HINT_APP_ID, "resettlered2");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS))
        fatal("SDL_Init: %s", SDL_GetError());
    bool fullscreen = opt_fullscreen >= 0 ? opt_fullscreen : settings_get("fullscreen", 0);
    /* SDL's fullscreen without a display mode is borderless at the desktop
     * resolution; the frame is scaled into it. */
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | (fullscreen ? SDL_WINDOW_FULLSCREEN : 0);
    /* Without it the window of a scaled desktop (Retina, Wayland) gets a
     * buffer in the system's units that is blurred up to the screen. On
     * Windows and X11 those units are pixels and it changes nothing. */
    flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef __ANDROID__
    android_window_flags(&flags);
    /* touch.c makes the mouse of the fingers; the launcher window keeps
     * SDL's, where a tap is all it needs */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "0");
#endif
    const SDL_DisplayMode *dm = SDL_GetDesktopDisplayMode(SDL_GetPrimaryDisplay());
    int win_w = 1280, win_h = 720;
    if (dm) {
        mode_pixels(dm, &desktop_w, &desktop_h);
        /* Start windowed mode in the display's widescreen aspect ratio so
         * widescreen gameplay fills the window without letterbox bars. */
        if (dm->w > 0 && dm->h > 0) {
            win_h = (int)(dm->h * 0.80f);
            win_w = (int)((long long)win_h * dm->w / dm->h);
            if (win_w > dm->w - 80) {
                win_w = dm->w - 80;
                win_h = (int)((long long)win_w * dm->h / dm->w);
            }
            if (win_h > dm->h - 100) {
                win_h = dm->h - 100;
                win_w = (int)((long long)win_h * dm->w / dm->h);
            }
            if (win_w < 1024) win_w = 1024;
            if (win_h < 600) win_h = 600;
        }
    }
    window = SDL_CreateWindow("Die Siedler II - ReSettlered II", win_w, win_h, flags);
    if (!window)
        fatal("SDL_CreateWindow: %s", SDL_GetError());
    platform_set_icon(window);
    renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer)
        fatal("SDL_CreateRenderer: %s", SDL_GetError());
    SDL_SetRenderVSync(renderer, 1);
    SDL_HideCursor();               /* the game draws its own pointer */
    SDL_AddEventWatch(app_events, NULL);
    refresh_window_metrics();
    overlay_init(window, renderer);
#ifdef __ANDROID__
    hud_init(window, renderer);
#endif
}

void platform_set_title(const char *t)
{
    SDL_LockMutex(frame_lock);
    snprintf(pending_title, sizeof pending_title, "%s", t);
    title_new = true;
    SDL_UnlockMutex(frame_lock);
}

void platform_set_fullscreen(bool on)
{
    settings_set("fullscreen", on);
    SDL_LockMutex(frame_lock);
    pending_fullscreen = on;
    SDL_UnlockMutex(frame_lock);
}

const char *platform_base_dir(void)
{
#ifdef __ANDROID__
    return android_base_dir();
#endif
    const char *base = SDL_GetBasePath();
    return base ? base : "./";
}

void platform_set_smooth(bool on)
{
    settings_set("smooth", on);
    SDL_LockMutex(frame_lock);
    pending_smooth = on;
    SDL_UnlockMutex(frame_lock);
}

/* Pixel art scaling keeps pixels even at factors like 1.5; it is new in
 * SDL 3.4, older versions get nearest. Smooth is plain linear filtering. */
static void apply_tex_scale_mode(SDL_Texture *t)
{
    if (!t)
        return;
    if (settings_get("smooth", 0))
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_LINEAR);
    else if (!SDL_SetTextureScaleMode(t, SDL_SCALEMODE_PIXELART))
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
}

static void set_scale_mode(void)
{
    apply_tex_scale_mode(texture);
    apply_tex_scale_mode(map_tex);
}

int platform_frames_taken(void)
{
    return SDL_GetAtomicInt(&frames_taken);
}

int platform_display_hz(void)
{
    return SDL_GetAtomicInt(&display_hz);
}

void platform_frame_shift(int x, int y, int w, int h, float dx, float dy, const uint8_t *mask)
{
    size_t n = (size_t)(w > 0 ? w : 0) * (size_t)(h > 0 ? h : 0);
    if (!mask || !n) {
        next_shift = (Shift){0};
        return;
    }
    if (next_mask_size < n) {
        SDL_free(next_mask);
        next_mask = SDL_malloc(n);
        next_mask_size = next_mask ? n : 0;
        if (!next_mask) {
            next_shift = (Shift){0};
            return;
        }
    }
    memcpy(next_mask, mask, n);
    next_shift = (Shift){(float)x, (float)y, (float)w, (float)h, dx, dy};
}

bool platform_shift_useful(void)
{
    return SDL_GetAtomicInt(&scale_pct) >= 150;
}

static bool shift_on(const Shift *s)
{
    return (s->dx != 0 || s->dy != 0) && s->w > 0 && s->h > 0;
}

/* With each picture: the map layer from the converted pixels and the mask */
static void make_layer(void)
{
    frame_shift = next_shift;
    if (!shift_on(&frame_shift))
        return;
    int x0 = (int)frame_shift.x, y0 = (int)frame_shift.y, w = (int)frame_shift.w, h = (int)frame_shift.h;
    /* a rectangle of an earlier, larger picture must not reach past this one */
    if (x0 < 0 || y0 < 0 || x0 + w > frame_w || y0 + h > frame_h) {
        DEBUG("map shift %dx%d at %d,%d left out, the picture is %dx%d", w, h, x0, y0, frame_w, frame_h);
        frame_shift = (Shift){0};
        return;
    }
    size_t n = (size_t)w * h;
    if (layer_size < n) {
        SDL_free(layer_pixels);
        layer_pixels = SDL_malloc(n * 4);
        layer_size = layer_pixels ? n : 0;
        if (!layer_pixels) {
            frame_shift = (Shift){0};
            return;
        }
    }
    for (int y = 0; y < h; y++) {
        const uint32_t *s = frame_pixels + (size_t)(y0 + y) * frame_w + x0;
        const uint8_t *m = next_mask + (size_t)y * w;
        uint32_t *d = layer_pixels + (size_t)y * w;
        for (int x = 0; x < w; x++)
            d[x] = m[x] ? s[x] : 0;
    }
    layer_new = true;
}

uint32_t *platform_map_begin(int map_w, int map_h)
{
    if (map_w <= 0 || map_h <= 0)
        return NULL;
    size_t mn = (size_t)map_w * (size_t)map_h;
    if (next_map_cap < mn) {
        SDL_free(next_map_px);
        next_map_px = SDL_malloc(mn * 4);
        next_map_cap = next_map_px ? mn : 0;
    }
    return next_map_px;
}

void platform_frame_map(const PlatformMapLayer *layer)
{
    if (!layer || !layer->alpha_mask ||
        layer->w <= 0 || layer->h <= 0 || layer->map_w <= 0 || layer->map_h <= 0 ||
        (layer->pixels_dirty && !next_map_px)) {
        next_map = (MapLayerState){0};
        next_map_dirty = false;
        return;
    }
    size_t un = (size_t)layer->w * (size_t)layer->h;
    if (next_map_mask_cap < un) {
        SDL_free(next_map_mask);
        next_map_mask = SDL_malloc(un);
        next_map_mask_cap = next_map_mask ? un : 0;
    }
    if (!next_map_mask) {
        next_map = (MapLayerState){0};
        next_map_dirty = false;
        return;
    }
    memcpy(next_map_mask, layer->alpha_mask, un);
    next_map = (MapLayerState){
        .active = true,
        .x = layer->x, .y = layer->y, .w = layer->w, .h = layer->h,
        .map_w = layer->map_w, .map_h = layer->map_h,
        .src_x = layer->src_x, .src_y = layer->src_y,
        .src_w = layer->src_w, .src_h = layer->src_h,
    };
    next_map_dirty = layer->pixels_dirty;
}

void platform_draw_map_bg(float ox, float oy, float kx, float ky)
{
    const MapLayerState *m = &shown_map;
    if (!m->active || !map_tex)
        return;
    SDL_RenderTexture(renderer, map_tex,
                      &(SDL_FRect){m->src_x, m->src_y, m->src_w, m->src_h},
                      &(SDL_FRect){ox + m->x * kx, oy + m->y * ky, m->w * kx, m->h * ky});
}

void platform_draw_map_layer(float ox, float oy, float kx, float ky)
{
    const Shift *s = &shown_shift;
    if (!shift_on(s) || !layer_tex)
        return;
    SDL_RenderTexture(renderer, layer_tex, &(SDL_FRect){s->dx, s->dy, s->w, s->h},
                      &(SDL_FRect){ox + s->x * kx, oy + s->y * ky, s->w * kx, s->h * ky});
}

bool platform_wait_taken(int before, int ms)
{
    if (!frame_lock)
        return true;
    SDL_LockMutex(frame_lock);
    if (SDL_GetAtomicInt(&frames_taken) == before)
        SDL_WaitConditionTimeout(frame_taken, frame_lock, ms);
    bool taken = SDL_GetAtomicInt(&frames_taken) != before;
    SDL_UnlockMutex(frame_lock);
    return taken;
}

void platform_submit_frame(const uint8_t *indexed, int w, int h, int pitch, const uint32_t *pal)
{
    SDL_LockMutex(frame_lock);
    if (w != frame_w || h != frame_h) {
        SDL_free(frame_pixels);
        frame_pixels = SDL_malloc((size_t)w * h * 4);
        frame_w = w;
        frame_h = h;
    }
    for (int y = 0; y < h; y++) {
        const uint8_t *s = indexed + (size_t)y * pitch;
        uint32_t *d = frame_pixels + (size_t)y * w;
        for (int x = 0; x < w; x++)
            d[x] = pal[s[x]];
    }
    frame_map = (MapLayerState){0};
    if (next_map.active && next_map_mask &&
        next_map.x >= 0 && next_map.y >= 0 &&
        next_map.x + next_map.w <= w && next_map.y + next_map.h <= h) {
        if (next_map_dirty && next_map_px) {
            /* Swap staging and active buffers instead of copying pixels
             * under frame_lock. */
            uint32_t *tmp_px = frame_map_px;
            size_t tmp_cap = frame_map_cap;
            frame_map_px = next_map_px;
            frame_map_cap = next_map_cap;
            next_map_px = tmp_px;
            next_map_cap = tmp_cap;
            frame_map_w = next_map.map_w;
            frame_map_h = next_map.map_h;
            map_tex_new = true;
            next_map_dirty = false;
        }
        if (frame_map_px && frame_map_w == next_map.map_w && frame_map_h == next_map.map_h) {
            /* Punch transparent holes in the UI texture where the high-res map
             * shows through; UI windows, border, toolbar and cursor keep 0xFF. */
            for (int j = 0; j < next_map.h; j++) {
                const uint8_t *mk = next_map_mask + (size_t)j * next_map.w;
                uint32_t *d = frame_pixels + (size_t)(next_map.y + j) * w + next_map.x;
                for (int i = 0; i < next_map.w; i++)
                    if (mk[i])
                        d[i] = 0;
            }
            frame_map = next_map;
        }
    }
    frame_new = true;
    make_layer();
    SDL_UnlockMutex(frame_lock);
}

/* SDL scancode to PC scancode set 1; values with 0x100 need an E0 prefix. */
static int pc_scancode(SDL_Scancode s)
{
    if (s >= SDL_SCANCODE_A && s <= SDL_SCANCODE_Z) {
        static const uint8_t letters[26] = {
            0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
            0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
        return letters[s - SDL_SCANCODE_A];
    }
    if (s >= SDL_SCANCODE_1 && s <= SDL_SCANCODE_0)
        return 0x02 + (s - SDL_SCANCODE_1);
    if (s >= SDL_SCANCODE_F1 && s <= SDL_SCANCODE_F10)
        return 0x3B + (s - SDL_SCANCODE_F1);
    switch (s) {
    case SDL_SCANCODE_RETURN: return 0x1C;
    case SDL_SCANCODE_ESCAPE: return 0x01;
    case SDL_SCANCODE_AC_BACK: return 0x01;     /* Android's back button */
    case SDL_SCANCODE_BACKSPACE: return 0x0E;
    case SDL_SCANCODE_TAB: return 0x0F;
    case SDL_SCANCODE_SPACE: return 0x39;
    case SDL_SCANCODE_MINUS: return 0x0C;
    case SDL_SCANCODE_EQUALS: return 0x0D;
    case SDL_SCANCODE_LEFTBRACKET: return 0x1A;
    case SDL_SCANCODE_RIGHTBRACKET: return 0x1B;
    case SDL_SCANCODE_BACKSLASH: return 0x2B;
    case SDL_SCANCODE_SEMICOLON: return 0x27;
    case SDL_SCANCODE_APOSTROPHE: return 0x28;
    case SDL_SCANCODE_GRAVE: return 0x29;
    case SDL_SCANCODE_COMMA: return 0x33;
    case SDL_SCANCODE_PERIOD: return 0x34;
    case SDL_SCANCODE_SLASH: return 0x35;
    case SDL_SCANCODE_NONUSBACKSLASH: return 0x56;
    case SDL_SCANCODE_F11: return 0x57;
    case SDL_SCANCODE_F12: return 0x58;
    case SDL_SCANCODE_LSHIFT: return 0x2A;
    case SDL_SCANCODE_RSHIFT: return 0x36;
    case SDL_SCANCODE_LCTRL: return 0x1D;
    case SDL_SCANCODE_RCTRL: return 0x11D;
    case SDL_SCANCODE_LALT: return 0x38;
    case SDL_SCANCODE_RALT: return 0x138;
    case SDL_SCANCODE_CAPSLOCK: return 0x3A;
    case SDL_SCANCODE_NUMLOCKCLEAR: return 0x45;
    case SDL_SCANCODE_SCROLLLOCK: return 0x46;
    case SDL_SCANCODE_UP: return 0x148;
    case SDL_SCANCODE_DOWN: return 0x150;
    case SDL_SCANCODE_LEFT: return 0x14B;
    case SDL_SCANCODE_RIGHT: return 0x14D;
    case SDL_SCANCODE_HOME: return 0x147;
    case SDL_SCANCODE_END: return 0x14F;
    case SDL_SCANCODE_PAGEUP: return 0x149;
    case SDL_SCANCODE_PAGEDOWN: return 0x151;
    case SDL_SCANCODE_INSERT: return 0x152;
    case SDL_SCANCODE_DELETE: return 0x153;
    case SDL_SCANCODE_KP_ENTER: return 0x11C;
    case SDL_SCANCODE_KP_DIVIDE: return 0x135;
    case SDL_SCANCODE_KP_MULTIPLY: return 0x37;
    case SDL_SCANCODE_KP_MINUS: return 0x4A;
    case SDL_SCANCODE_KP_PLUS: return 0x4E;
    case SDL_SCANCODE_KP_PERIOD: return 0x53;
    case SDL_SCANCODE_KP_0: return 0x52;
    case SDL_SCANCODE_KP_1: return 0x4F;
    case SDL_SCANCODE_KP_2: return 0x50;
    case SDL_SCANCODE_KP_3: return 0x51;
    case SDL_SCANCODE_KP_4: return 0x4B;
    case SDL_SCANCODE_KP_5: return 0x4C;
    case SDL_SCANCODE_KP_6: return 0x4D;
    case SDL_SCANCODE_KP_7: return 0x47;
    case SDL_SCANCODE_KP_8: return 0x48;
    case SDL_SCANCODE_KP_9: return 0x49;
    default: return -1;
    }
}

/* the display's refresh rate, 0 when SDL does not know it */
static int refresh_hz(void)
{
    const SDL_DisplayMode *m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
    return m ? (int)(m->refresh_rate + 0.5f) : 0;
}

static void present(void)
{
    SDL_LockMutex(frame_lock);
    if (title_new) {
        SDL_SetWindowTitle(window, pending_title);
        title_new = false;
    }
    if (pending_fullscreen >= 0) {
        SDL_SetWindowFullscreen(window, pending_fullscreen);
        pending_fullscreen = -1;
    }
    if (pending_smooth >= 0 && texture)
        set_scale_mode();
    pending_smooth = -1;
    bool shown_new = frame_new;
    uint64_t upload_start = host_time_us();
    if (frame_new) {
        if (!texture || tex_w != frame_w || tex_h != frame_h) {
            if (texture)
                SDL_DestroyTexture(texture);
            texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                        SDL_TEXTUREACCESS_STREAMING, frame_w, frame_h);
            tex_blend = false;
            SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE);
            set_scale_mode();
#ifndef __ANDROID__
            /* on a phone hud.c places the picture and its buttons */
            SDL_SetRenderLogicalPresentation(renderer, frame_w, frame_h,
                                             SDL_LOGICAL_PRESENTATION_LETTERBOX);
#endif
            tex_w = frame_w;
            tex_h = frame_h;
        }
        bool need_blend = frame_map.active;
        if (need_blend != tex_blend) {
            SDL_SetTextureBlendMode(texture, need_blend ? SDL_BLENDMODE_BLEND : SDL_BLENDMODE_NONE);
            tex_blend = need_blend;
        }
        SDL_UpdateTexture(texture, NULL, frame_pixels, frame_w * 4);
        frame_new = false;
        shown_map = frame_map;
        if (shown_map.active && map_tex_new && frame_map_px) {
            int mw = shown_map.map_w, mh = shown_map.map_h;
            if (!map_tex || map_tex_w != mw || map_tex_h != mh) {
                if (map_tex)
                    SDL_DestroyTexture(map_tex);
                map_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                            SDL_TEXTUREACCESS_STREAMING, mw, mh);
                apply_tex_scale_mode(map_tex);
                map_tex_w = mw;
                map_tex_h = mh;
            }
            if (map_tex)
                SDL_UpdateTexture(map_tex, NULL, frame_map_px, mw * 4);
            map_tex_new = false;
        }
        shown_shift = frame_shift;
        if (shift_on(&shown_shift) && layer_new) {
            int w = (int)shown_shift.w, h = (int)shown_shift.h;
            if (!layer_tex || layer_w != w || layer_h != h) {
                if (layer_tex)
                    SDL_DestroyTexture(layer_tex);
                layer_tex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                              SDL_TEXTUREACCESS_STREAMING, w, h);
                SDL_SetTextureBlendMode(layer_tex, SDL_BLENDMODE_BLEND);
                layer_w = w;
                layer_h = h;
            }
            if (layer_tex) {
                SDL_SetTextureScaleMode(layer_tex, settings_get("smooth", 0) ? SDL_SCALEMODE_LINEAR : SDL_SCALEMODE_NEAREST);
                SDL_UpdateTexture(layer_tex, NULL, layer_pixels, w * 4);
            }
            layer_new = false;
        }
        SDL_AddAtomicInt(&frames_taken, 1);
        SDL_BroadcastCondition(frame_taken);
    }
    SDL_UnlockMutex(frame_lock);
    refresh_window_metrics();
    int ow, oh;
    if (tex_w > 0 && tex_h > 0 && SDL_GetRenderOutputSize(renderer, &ow, &oh))
        SDL_SetAtomicInt(&scale_pct, (int)(100.f * SDL_min((float)ow / tex_w, (float)oh / tex_h)));
    int hz = refresh_hz();
    SDL_SetAtomicInt(&display_hz, hz);
    stats_present(host_time_us() - upload_start, shown_new, hz);
#ifdef __ANDROID__
    hud_present(texture, tex_w, tex_h);
#else
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
    SDL_RenderClear(renderer);
    if (texture) {
        platform_draw_map_bg(0, 0, 1, 1);
        SDL_RenderTexture(renderer, texture, NULL, NULL);
        /* the map again, moved on by the fraction the game could not scroll;
         * the logical presentation makes these the game's pixels */
        if (!shown_map.active)
            platform_draw_map_layer(0, 0, 1, 1);
    }
    if (overlay_is_open()) {
        if (captured) {
            SDL_SetWindowRelativeMouseMode(window, false);
            captured = false;
        }
        if (mouse_buttons) {
            mouse_buttons = 0;
            input_push_mouse_rel(0, 0, 0);
        }
        SDL_SetRenderLogicalPresentation(renderer, 0, 0, SDL_LOGICAL_PRESENTATION_DISABLED);
        overlay_draw(true);
        if (tex_w > 0 && tex_h > 0)
            SDL_SetRenderLogicalPresentation(renderer, tex_w, tex_h,
                                             SDL_LOGICAL_PRESENTATION_LETTERBOX);
    }
    stats_draw(renderer);
    SDL_RenderPresent(renderer);
#endif
}

static void write_shot(const char *path)
{
    SDL_LockMutex(frame_lock);
    if (frame_pixels && frame_map.active && frame_map_px && frame_map.w > 0 && frame_map.h > 0) {
        /* Composite the high-resolution map and scaled UI at full map detail
         * so screenshots (and headless tests) match what is presented. */
        double sx = (double)frame_map.map_w / frame_map.w;
        double sy = (double)frame_map.map_h / frame_map.h;
        if (sx < 1.0) sx = 1.0;
        if (sy < 1.0) sy = 1.0;
        int ow = (int)SDL_lround(frame_w * sx);
        int oh = (int)SDL_lround(frame_h * sy);
        if (ow > VIDEO_MAX_W) ow = VIDEO_MAX_W;
        if (oh > VIDEO_MAX_H) oh = VIDEO_MAX_H;
        uint32_t *comp = SDL_malloc((size_t)ow * (size_t)oh * 4);
        if (comp) {
            for (int y = 0; y < oh; y++) {
                int uy = (int)((long long)y * frame_h / oh);
                if (uy >= frame_h) uy = frame_h - 1;
                const uint32_t *urow = frame_pixels + (size_t)uy * frame_w;
                uint32_t *dst = comp + (size_t)y * ow;
                for (int x = 0; x < ow; x++) {
                    int ux = (int)((long long)x * frame_w / ow);
                    if (ux >= frame_w) ux = frame_w - 1;
                    uint32_t p = urow[ux];
                    if ((p >> 24) != 0) {
                        dst[x] = p;
                    } else {
                        double u = ((double)x * frame_w / ow - frame_map.x) / frame_map.w;
                        double v = ((double)y * frame_h / oh - frame_map.y) / frame_map.h;
                        int mx = (int)(frame_map.src_x + u * frame_map.src_w);
                        int my = (int)(frame_map.src_y + v * frame_map.src_h);
                        if (mx < 0) mx = 0;
                        if (my < 0) my = 0;
                        if (mx >= frame_map.map_w) mx = frame_map.map_w - 1;
                        if (my >= frame_map.map_h) my = frame_map.map_h - 1;
                        dst[x] = frame_map_px[(size_t)my * frame_map.map_w + mx];
                    }
                }
            }
            if (png_write(path, comp, ow, oh))
                INFO("screenshot %s (%dx%d composited)", path, ow, oh);
            SDL_free(comp);
        }
    } else if (frame_pixels && png_write(path, frame_pixels, frame_w, frame_h)) {
        INFO("screenshot %s", path);
    }
    SDL_UnlockMutex(frame_lock);
}

static void save_shot(const char *name)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s.png", opt_shot_dir ? opt_shot_dir : ".", name);
    if (!opt_headless && overlay_is_open()) {
        ui_shot(path);
        return;
    }
    write_shot(path);
}

/* PrintScreen: into --shots if given, else screenshots/ in a data folder
 * that keeps everything (user_contained), else Pictures/ReSettlered2 (or the preferences folder), named
 * after the time */
static void player_shot(void)
{
    char stamp[64], name[96], path[1024];
    time_t now = time(NULL);
    strftime(stamp, sizeof stamp, "%Y-%m-%d %H-%M-%S", localtime(&now));
    snprintf(name, sizeof name, "ReSettlered II %s", stamp);
    if (opt_shot_dir) {
        save_shot(name);
        return;
    }
    /* both folders end with a path separator */
    char *pref = NULL;
    const char *base, *folder = RT_DIR_NAME;
    if (user_contained()) {
        base = user_dir();
        folder = "screenshots";
    } else {
        base = SDL_GetUserFolder(SDL_FOLDER_PICTURES);
        if (!base)
            base = pref = SDL_GetPrefPath("", RT_DIR_NAME);
    }
    if (!base)
        return;
    snprintf(path, sizeof path, "%s%s", base, folder);
    SDL_CreateDirectory(path);
    snprintf(path, sizeof path, "%s%s/%s.png", base, folder, name);
    SDL_free(pref);
    if (!opt_headless && overlay_is_open()) {
        ui_shot(path);
        return;
    }
    write_shot(path);
}

/* Test script: one action per line, "<seconds> <action> [args]".
 *   2.5 mouse 320 240      move the pointer (game pixels)
 *   3.0 click 320 240 [r]  press and release the left (or right) button
 *   3.5 down 320 240 [r|m] press (and hold) the left (right, middle) button
 *   3.9 up 340 240 [r|m]   release it
 *   4.0 key 1c             press and release a set-1 scancode (hex; 1xx
 *                          for the E0 keys, 14b is the left arrow)
 *   4.2 keydown 11         hold a key ...
 *   4.8 keyup 11           ... and let go
 *   4.5 wheel 2            turn the mouse wheel two steps away from the player
 *   4.8 resize 2560 1440   change the simulated (headless) or window size
 *   4.9 set ui_scale 150   change a setting as the overlay's button does
 *   5.0 shot menu          save <shot dir>/menu.png
 *   9.0 quit */
typedef struct {
    double t;
    char action[16];
    int a, b;
    char arg[64];
} ScriptStep;
static ScriptStep script[256];
static int script_len, script_pos;

static void load_script(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f)
        fatal("cannot open script %s", path);
    char line[256];
    while (fgets(line, sizeof line, f) && script_len < 256) {
        ScriptStep st = {0};
        if (line[0] == '#' || sscanf(line, "%lf %15s", &st.t, st.action) < 2)
            continue;
        char *rest = line;
        for (int k = 0; k < 2; k++) {
            while (*rest == ' ' || *rest == '\t') rest++;
            while (*rest && *rest != ' ' && *rest != '\t' && *rest != '\n') rest++;
        }
        if (!strncmp(st.action, "key", 3))
            st.a = (int)strtol(rest, NULL, 16);
        else if (!strcmp(st.action, "shot"))
            sscanf(rest, "%63s", st.arg);
        else if (!strcmp(st.action, "set"))
            sscanf(rest, "%63s %d", st.arg, &st.a);
        else
            sscanf(rest, "%d %d %63s", &st.a, &st.b, st.arg);
        script[script_len++] = st;
    }
    fclose(f);
}

static bool run_script(double t)
{
    while (script_pos < script_len && script[script_pos].t <= t) {
        ScriptStep *st = &script[script_pos++];
        if (!strcmp(st->action, "mouse")) {
            input_push_mouse(st->a, st->b, mouse_buttons);
        } else if (!strcmp(st->action, "rel")) {
            /* what a captured right-drag sends; headless has no capture */
            input_push_mouse_rel(st->a, st->b, mouse_buttons);
        } else if (!strcmp(st->action, "click")) {
            int bit = st->arg[0] == 'r' ? 2 : st->arg[0] == 'm' ? 4 : 1;
            input_push_mouse(st->a, st->b, mouse_buttons);
            input_push_mouse(st->a, st->b, mouse_buttons | bit);
            input_push_mouse(st->a, st->b, mouse_buttons);
        } else if (!strcmp(st->action, "down") || !strcmp(st->action, "up")) {
            int bit = st->arg[0] == 'r' ? 2 : st->arg[0] == 'm' ? 4 : 1;
            if (st->action[0] == 'd')
                mouse_buttons |= bit;
            else
                mouse_buttons &= ~bit;
            input_push_mouse(st->a, st->b, mouse_buttons);
        } else if (!strcmp(st->action, "key")) {
            input_push_key(st->a, true);
            input_push_key(st->a, false);
        } else if (!strcmp(st->action, "keydown") || !strcmp(st->action, "keyup")) {
            input_push_key(st->a, st->action[3] == 'd');
        } else if (!strcmp(st->action, "wheel")) {
            input_push_wheel(st->a);
        } else if (!strcmp(st->action, "resize")) {
            if (st->a > 0 && st->b > 0) {
                if (opt_headless) {
                    SDL_SetAtomicInt(&live_out_w, st->a);
                    SDL_SetAtomicInt(&live_out_h, st->b);
                    SDL_SetAtomicInt(&live_disp_w, st->a);
                    SDL_SetAtomicInt(&live_disp_h, st->b);
                    INFO("script: resize %dx%d", st->a, st->b);
                } else if (window) {
                    SDL_SetWindowSize(window, st->a, st->b);
                    refresh_window_metrics();
                }
            }
        } else if (!strcmp(st->action, "set")) {
            static const struct { const char *key; uint32_t change; } live[] = {
                {"ui_scale", PLATFORM_CHANGE_UI_SCALE},
                {"dynamic_res", PLATFORM_CHANGE_DYNAMIC_RES},
                {"discord", PLATFORM_CHANGE_DISCORD},
            };
            if (!strcmp(st->arg, "ui_scale"))
                opt_ui_scale = 0;
            else if (!strcmp(st->arg, "map_scale"))
                opt_map_scale = 0;
            else if (!strcmp(st->arg, "dynamic_res"))
                opt_res = false;
            settings_set(st->arg, st->a);
            for (size_t k = 0; k < sizeof live / sizeof live[0]; k++)
                if (!strcmp(st->arg, live[k].key))
                    platform_notify_change(live[k].change);
            INFO("script: set %s %d", st->arg, st->a);
        } else if (!strcmp(st->action, "uiclick")) {
            ui_click((float)st->a, (float)st->b);
        } else if (!strcmp(st->action, "options")) {
            overlay_toggle();
        } else if (!strcmp(st->action, "shot")) {
            save_shot(st->arg);
        } else if (!strcmp(st->action, "quit")) {
            return false;
        }
    }
    return true;
}

static void run_headless(void)
{
    uint64_t start = host_time_us(), next_shot = start;
    int n = 0;
    for (;;) {
        host_sleep_us(10000);
        uint64_t now = host_time_us();
        double t = (now - start) / 1e6;
        if (!run_script(t))
            return;
        if (opt_quit_after > 0 && t >= opt_quit_after)
            return;
        if (opt_shot_ms > 0 && now >= next_shot) {
            char name[32];
            snprintf(name, sizeof name, "shot_%04d", n++);
            save_shot(name);
            next_shot = now + (uint64_t)opt_shot_ms * 1000;
        }
    }
}

void platform_run(void)
{
    if (opt_script)
        load_script(opt_script);
    if (opt_headless) {
        run_headless();
        return;
    }
    uint64_t start = host_time_us();
    for (;;) {
        double t = (host_time_us() - start) / 1e6;
        if (!run_script(t) || (opt_quit_after > 0 && t >= opt_quit_after))
            return;
        SDL_Event ev;
#ifdef __ANDROID__
        touch_poll();
#endif
        while (SDL_PollEvent(&ev)) {
            if (overlay_event(&ev))
                continue;
            SDL_ConvertEventToRenderCoordinates(renderer, &ev);
#ifdef __ANDROID__
            if (hud_event(&ev))
                continue;
#endif
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                INFO("window closed");
                return;
            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_DISPLAY_CHANGED:
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
            case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
            case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
                refresh_window_metrics();
                break;
            case SDL_EVENT_KEY_DOWN:
            case SDL_EVENT_KEY_UP: {
                if (ev.key.scancode == SDL_SCANCODE_RETURN && (ev.key.mod & SDL_KMOD_ALT)) {
                    if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat) {
                        bool fs = (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
                        SDL_SetWindowFullscreen(window, !fs);
                        settings_set("fullscreen", !fs);
                    }
                    break;
                }
                if (ev.key.scancode == SDL_SCANCODE_O && (ev.key.mod & SDL_KMOD_ALT)) {
                    if (ev.type == SDL_EVENT_KEY_DOWN && !ev.key.repeat)
                        overlay_toggle();
                    break;
                }
                if (ev.key.scancode == SDL_SCANCODE_PRINTSCREEN && ev.type == SDL_EVENT_KEY_DOWN) {
                    player_shot();
                    break;
                }
                int sc = pc_scancode(ev.key.scancode);
                if (sc >= 0)
                    input_push_key(sc, ev.type == SDL_EVENT_KEY_DOWN);
                break;
            }
#ifdef __ANDROID__
            case SDL_EVENT_FINGER_DOWN:
            case SDL_EVENT_FINGER_MOTION:
            case SDL_EVENT_FINGER_UP:
            case SDL_EVENT_FINGER_CANCELED:
                touch_event(&ev);
                break;
#endif
            case SDL_EVENT_MOUSE_WHEEL: {
                /* whole steps; touchpads deliver fractions */
                static float acc;
                acc += ev.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -ev.wheel.y : ev.wheel.y;
                int steps = (int)acc;
                if (steps) {
                    acc -= (float)steps;
                    input_push_wheel(steps);
                }
                break;
            }
            case SDL_EVENT_MOUSE_MOTION:
                if (captured) {
                    rel_rest_x += ev.motion.xrel;
                    rel_rest_y += ev.motion.yrel;
                    int dx = (int)rel_rest_x, dy = (int)rel_rest_y;
                    rel_rest_x -= (float)dx;
                    rel_rest_y -= (float)dy;
                    if (dx || dy)
                        input_push_mouse_rel(dx, dy, mouse_buttons);
                } else
                    input_push_mouse((int)ev.motion.x, (int)ev.motion.y, mouse_buttons);
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP: {
                int bit = ev.button.button == SDL_BUTTON_LEFT ? 1
                        : ev.button.button == SDL_BUTTON_RIGHT ? 2
                        : ev.button.button == SDL_BUTTON_MIDDLE ? 4 : 0;
                if (ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
                    mouse_buttons |= bit;
                else
                    mouse_buttons &= ~bit;
                if (captured)
                    input_push_mouse_rel(0, 0, mouse_buttons);
                else
                    input_push_mouse((int)ev.button.x, (int)ev.button.y, mouse_buttons);
                /* Right-drag moves the map, the game's way or by grabbing it
                 * (camera.c). The game holds its drawn pointer still all the
                 * while, so the host pointer is captured like a DOS mouse
                 * driver's: it cannot run into the window edge unseen and
                 * stop the drag, and goes back onto the game's pointer
                 * afterwards. */
                if (bit == 2 && ev.type == SDL_EVENT_MOUSE_BUTTON_DOWN && !captured) {
                    rel_rest_x = rel_rest_y = 0;
                    captured = SDL_SetWindowRelativeMouseMode(window, true);
                } else if (bit == 2 && ev.type == SDL_EVENT_MOUSE_BUTTON_UP && captured) {
                    SDL_SetWindowRelativeMouseMode(window, false);
                    captured = false;
                    int gx, gy;
                    float wx, wy;
                    if (input_game_pointer(&gx, &gy) &&
                        SDL_RenderCoordinatesToWindow(renderer, (float)gx, (float)gy, &wx, &wy))
                        SDL_WarpMouseInWindow(window, wx, wy);
                }
                break;
            }
            default:
                break;
            }
        }
        present();                  /* blocks on vsync */
    }
}
