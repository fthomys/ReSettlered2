/* Zooming into the map with the mouse wheel, and independent map resolution
 * (UI scale vs map scale).
 *
 * The map view (a window with vtable 0x5b496c, drawn by 0x448b58) renders
 * the landscape into its own 8-bit buffer through 0x477388, draws a few
 * icons on top and lets the window system copy the buffer to the screen.
 *
 * When Map scale matches the UI (map_scale == 0), or in split screen, this
 * file works in place: right after the renderer, it enlarges a part of the
 * buffer, so the landscape and everything on it grows while the windows,
 * the frame and the pointer keep their size. The game still renders the
 * whole view at its own scale, so zooming shows less of the map, never
 * more: 100% is the farthest out. The renderer may build on what it left in
 * the buffer, so the buffer gets its unzoomed content back before every
 * render.
 *
 * When Map scale is set independently (map_scale > 0) in single-player mode,
 * the game's UI keeps running at the chosen UI resolution while the main
 * map view renders into a separate high-resolution guest bitmap. The
 * high-resolution terrain ring buffer and output bitmaps stay installed on
 * the view object between frames so out-of-band terrain updates (building
 * or upgrading roads, lifting fog of war, border changes via 0x47700f) draw
 * directly into the high-resolution ring buffer; original game-owned
 * pointers are restored when Map scale returns to Match UI or before the
 * game window is destroyed (match exit or live resize). The UI's own map
 * bitmap is filled with a sentinel palette index before the game draws its
 * top-right status icons and UI windows on top; the SDL compositor draws
 * the high-resolution map behind the UI with matching pixels made
 * transparent, handling both wheel zoom and sub-pixel smooth scrolling
 * directly on the GPU.
 *
 * Mouse events on the map are moved to the spot the shown picture puts
 * under the pointer, and right-drag scrolling slows down by the zoom so the
 * map still follows the mouse. Zoom is per map view (split screen has two);
 * the last level used is remembered in the runtime's settings.ini.
 *
 * Only the game window's own map view is zoomed or scaled. The observation
 * window and one other dialog have map views of the same class, and the
 * game already enlarges the observation window by itself (it has its own
 * magnifier), so zooming it as well showed everything far too close. Those
 * views are left as the game draws them, stay opaque over the
 * high-resolution map, and while the pointer is on one of their windows the
 * wheel and the middle button do nothing to the map behind it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "features.h"
#include "host.h"
#include "patchlist.h"

MOD("zoom", NULL);

static const int levels[] = {100, 125, 150, 175, 200, 250, 300, 400, 500, 600};
#define NLEVELS (int)(sizeof levels / sizeof levels[0])

/* Where the UI's map area holds this index, the map shows through. 0xFE is
 * magenta in PAL5 and PAL7, so nothing drawn on every landscape uses it
 * (the buttons, the toolbar and the markers use 0xFC as black). In PAL6 it
 * is a dark brown of Wasteland's terrain, which also appears in the
 * minimap and the observation window; both are windows and stay opaque. */
#define MAP_KEY_BYTE 0xFEu

/* Guest bitmap object (0x27 bytes) and its pixel data object (0x18 bytes),
 * sized at least to the display or grown geometrically up to
 * VIDEO_MAX_W * VIDEO_MAX_H so repeated resizes keep mod_alloc bounded. */
#define HR_MAX_PIXELS ((uint32_t)VIDEO_MAX_W * (uint32_t)VIDEO_MAX_H)
typedef struct {
    uint32_t bmp_obj;           /* 0x30 bytes */
    uint32_t data_obj;          /* 0x20 bytes */
    uint32_t pixels;            /* pixel buffer in guest memory */
    uint32_t cap;               /* allocated pixel buffer capacity */
} GuestBmp;

typedef struct {
    uint32_t window;
    uint32_t pixels;            /* guest address of the UI map buffer */
    int w, h, pitch;
    uint8_t *copy;              /* the renderer's unzoomed picture (in-place mode) */
    bool zoomed;                /* the UI buffer holds the enlarged picture */
    int level;
    double ox, oy;              /* top left of the shown part, map pixels */
    double fx, fy;              /* camera_fraction at the last render, map pixels */
    double sub_x, sub_y;        /* what enlarge left of it, in buffer pixels */
    uint64_t drawn_us;          /* when FN_MAP_DRAW last drew it */

    /* High-resolution map state (independent UI scale vs map scale) */
    bool hr_active;             /* true when rendering into hr_out instead of UI buffer */
    bool hr_inited;             /* true once hr_terrain has been rendered for current geometry */
    bool hr_installed;          /* true while hr_terrain/hr_out are installed on hr_view */
    bool ui_keyed;              /* true once UI map buffer was filled with MAP_KEY_BYTE */
    int hr_w, hr_h;             /* dimensions of high-res map buffer */
    int prev_map_w, prev_map_h; /* dimensions last baked into the view's scroll origin */
    bool pending_hr_active;     /* debounce target while dragging a window border */
    int pending_hr_w, pending_hr_h;
    uint64_t pending_hr_us;
    uint32_t hr_view;           /* view object ([window + 0x1f]) with hr bitmaps installed */
    uint32_t orig_terrain;      /* saved [view + 0x2a] */
    uint32_t orig_out36;        /* saved [view + 0x36] */
    uint32_t orig_out42;        /* saved [view + 0x42] */
    uint32_t orig_area;         /* saved [view + 0x46] */
    uint8_t orig_rect22[8];     /* saved [view + 0x22..+0x29] */
    uint8_t orig_rect2e[8];     /* saved [view + 0x2e..+0x35] */
    uint8_t orig_rect3a[8];     /* saved [view + 0x3a..+0x41] */
} View;

typedef struct {
    int x, y, w, h;
    uint64_t seen_us;
} OtherWin;

static View views[2];
static GuestBmp hr_terrain;     /* internal scrolling ring buffer ([view + 0x2a]) */
static GuestBmp hr_out;         /* rendered map output ([view + 0x36/0x42]) */
static View *cur;               /* the view being drawn */
static int pending;             /* wheel steps not applied yet */
static uint64_t covered_us;     /* when the pointer was last on another view's window */
static OtherWin others[4];
/* World pixel at screen center saved right before a live window resize,
 * indexed by split-screen slot (0 single-player / left, 1 right). */
static struct {
    bool valid;
    int32_t x, y;
} saved_cam[2];

static int percent(const View *v)
{
    return levels[v->level];
}

static int saved_level(void)
{
    int p = settings_get("zoom", 100), best = 0;
    for (int i = 0; i < NLEVELS; i++)
        if (levels[i] <= p)
            best = i;
    return best;
}

/* The game window (vtable 0x575010) keeps its map view at +0xd9, the
 * observation window at +0x6f of its own frame window. */
static bool is_main(uint32_t window)
{
    uint32_t parent = RD(window + 0xc);
    return parent && RD(parent) == GAME_WINDOW_VTABLE && RD(parent + 0xd9) == window;
}

/* Window positions count from the parent's, up to the game window. */
static void screen_pos(uint32_t window, int *x, int *y)
{
    *x = *y = 0;
    for (int depth = 0; window && depth < 8; depth++, window = RD(window + 0xc)) {
        *x += (int16_t)RW(window + 4);
        *y += (int16_t)RW(window + 6);
    }
}

/* Called while the game draws another map view: notes its frame rectangle
 * (for opaque UI masking) and whether the pointer is on the window around
 * it (title, buttons and all). The note lapses once the window is no longer
 * drawn, that is, once it is closed. */
static void note_other(uint32_t window)
{
    uint32_t frame = RD(window + 0xc);
    int x, y, w, h, px, py;
    if (!frame)
        return;
    screen_pos(frame, &x, &y);
    w = (int16_t)RW(frame + 8);
    h = (int16_t)RW(frame + 0xa);
    uint64_t now = host_time_us();
    int slot = 0;
    uint64_t oldest = ~(uint64_t)0;
    for (int i = 0; i < 4; i++) {
        if (others[i].x == x && others[i].y == y && others[i].w == w && others[i].h == h) {
            slot = i;
            break;
        }
        if (others[i].seen_us < oldest) {
            oldest = others[i].seen_us;
            slot = i;
        }
    }
    others[slot] = (OtherWin){x, y, w, h, now};
    if (input_game_pointer(&px, &py) && px >= x && py >= y && px < x + w && py < y + h)
        covered_us = now;
}

static bool pointer_on_other(void)
{
    return covered_us && host_time_us() - covered_us < 200000;
}

static void screen_size(int *w, int *h)
{
    uint32_t s = RD(SCREEN);
    *w = s ? (int16_t)RW(s + 4) : 640;
    *h = s ? (int16_t)RW(s + 6) : 480;
}

/* Split-screen game windows carry 1 (left) or 2 (right) at parent + 0x9b
 * and fill half the screen width; single-player carries 0. The compositor
 * has one high-res map layer, so split screen renders in place. */
static bool is_split_screen(uint32_t window, int ui_w, int scr_w)
{
    uint32_t parent = RD(window + 0xc);
    if (parent && RB(parent + 0x9b) != 0)
        return true;
    return scr_w > 0 && ui_w * 2 <= scr_w;
}

/* Desired high-resolution map dimensions for the current UI viewport,
 * returning false when the map should render at the UI's own scale. */
static bool target_hr_size(uint32_t window, int ui_w, int ui_h, int *out_w, int *out_h)
{
    int map_scale = opt_map_scale ? opt_map_scale : settings_get("map_scale", 0);
    if (map_scale <= 0 || ui_w <= 0 || ui_h <= 0)
        return false;
    int scr_w, scr_h;
    screen_size(&scr_w, &scr_h);
    if (scr_w <= 0 || scr_h <= 0 || is_split_screen(window, ui_w, scr_w))
        return false;
    double rx, ry;
    int ow = 0, oh = 0;
    platform_output_size(&ow, &oh);
    if (ow <= 0 || oh <= 0) {
        ow = desktop_w;
        oh = desktop_h;
    }
    if (ow > 0 && oh > 0) {
        double sx = (double)ow / scr_w;
        double sy = (double)oh / scr_h;
        double fit = sx < sy ? sx : sy;
        rx = ry = fit * (100.0 / map_scale);
    } else {
        /* Without a known window or desktop size, treat map_scale relative to 100% */
        rx = ry = 100.0 / map_scale;
    }
    int mw = ((int)floor(ui_w * rx + 0.5)) & ~3;
    int mh = ((int)floor(ui_h * ry + 0.5)) & ~1;
    if (mw < 320) mw = 320;
    if (mh < 200) mh = 200;
    if (mw > VIDEO_MAX_W) mw = VIDEO_MAX_W;
    if (mh > VIDEO_MAX_H) mh = VIDEO_MAX_H;
    /* Keep dimensions within the game's pixel bounds for the current map
     * if smaller than the screen, no extra work when already 1:1. */
    if (mw == ui_w && mh == ui_h)
        return false;
    *out_w = mw;
    *out_h = mh;
    return true;
}

/* Ensures a reusable guest bitmap has room for w * h pixels, cloning the
 * vtables and header fields from the game's original bitmap `tmpl`. Starts
 * at the display's pixel count (at least 4 MiB) and doubles geometrically
 * up to VIDEO_MAX_W * VIDEO_MAX_H so dragging a window never exhausts
 * mod_alloc's arena. */
static void prepare_guest_bmp(GuestBmp *b, uint32_t tmpl, int w, int h)
{
    uint32_t need = (uint32_t)w * (uint32_t)h;
    if (!b->bmp_obj)
        b->bmp_obj = mod_alloc(0x30);
    if (!b->data_obj)
        b->data_obj = mod_alloc(0x20);
    if (b->cap < need) {
        uint32_t cap = b->cap ? b->cap * 2 : 4u * 1024u * 1024u;
        int dw = 0, dh = 0;
        platform_display_size(&dw, &dh);
        if (dw > 0 && dh > 0) {
            uint64_t disp = (uint64_t)dw * (uint64_t)dh;
            if (disp > HR_MAX_PIXELS)
                disp = HR_MAX_PIXELS;
            if (cap < (uint32_t)disp)
                cap = (uint32_t)disp;
        }
        while (cap < need && cap < HR_MAX_PIXELS)
            cap = cap > HR_MAX_PIXELS / 2 ? HR_MAX_PIXELS : cap * 2;
        if (cap < need)
            cap = need;
        if (cap > HR_MAX_PIXELS)
            cap = HR_MAX_PIXELS;
        b->pixels = mod_alloc(cap);
        b->cap = cap;
    }
    memcpy(MEM + b->bmp_obj, MEM + tmpl, 0x27);
    uint32_t tmpl_data = RD(tmpl + 0x14);
    if (tmpl_data)
        memcpy(MEM + b->data_obj, MEM + tmpl_data, 0x18);
    WD(b->data_obj + 0x04, need);
    WD(b->data_obj + 0x09, b->pixels);
    /* Both clipping rect (+0x04) and bitmap rect (+0x0c) must cover w x h */
    WW(b->bmp_obj + 0x04, 0);
    WW(b->bmp_obj + 0x06, 0);
    WW(b->bmp_obj + 0x08, (uint16_t)w);
    WW(b->bmp_obj + 0x0a, (uint16_t)h);
    WW(b->bmp_obj + 0x0c, 0);
    WW(b->bmp_obj + 0x0e, 0);
    WW(b->bmp_obj + 0x10, (uint16_t)w);
    WW(b->bmp_obj + 0x12, (uint16_t)h);
    WD(b->bmp_obj + 0x14, b->data_obj);
    WW(b->bmp_obj + 0x18, (uint16_t)w);
    WB(b->bmp_obj + 0x1e, 0);
    WW(b->bmp_obj + 0x23, 0);
    WW(b->bmp_obj + 0x25, 0);
}

/* At most two map views exist at a time. A window the table does not know
 * replaces the entry used longest ago, whose window is gone. */
static View *find(uint32_t window, bool create)
{
    static int next;
    for (int i = 0; i < 2; i++)
        if (views[i].window == window)
            return &views[i];
    if (!create)
        return NULL;
    View *v = &views[next];
    next ^= 1;
    free(v->copy);
    *v = (View){.window = window, .level = saved_level()};
    input_drag_percent = 100 * 100 / percent(v);
    return v;
}

/* Screen position of the buffer's top left corner, as 0x4494ac reckons it:
 * the window's position plus its parent's. */
static void origin(const View *v, int *x, int *y)
{
    uint32_t parent = RD(v->window + 0xc);
    *x = (int16_t)RW(v->window + 4) + (parent ? (int16_t)RW(parent + 4) : 0);
    *y = (int16_t)RW(v->window + 6) + (parent ? (int16_t)RW(parent + 6) : 0);
}

static int map_w(const View *v) { return v->hr_active ? v->hr_w : v->w; }
static int map_h(const View *v) { return v->hr_active ? v->hr_h : v->h; }

static double map_per_ui_x(const View *v)
{
    if (v->w <= 0)
        return 1.0;
    return ((double)map_w(v) / v->w) * 100.0 / percent(v);
}

static double map_per_ui_y(const View *v)
{
    if (v->h <= 0)
        return 1.0;
    return ((double)map_h(v) / v->h) * 100.0 / percent(v);
}

static void update_drag_percent(const View *v)
{
    int p = (int)floor(100.0 * map_per_ui_x(v) + 0.5);
    input_drag_percent = p < 10 ? 10 : p > 1000 ? 1000 : p;
}

static void clamp_origin(View *v)
{
    double mw = map_w(v), mh = map_h(v);
    double vw = mw * 100.0 / percent(v), vh = mh * 100.0 / percent(v);
    v->ox = v->ox < 0 ? 0 : v->ox > mw - vw ? mw - vw : v->ox;
    v->oy = v->oy < 0 ? 0 : v->oy > mh - vh ? mh - vh : v->oy;
}

static int cam_slot(uint32_t game_window)
{
    return game_window && RB(game_window + 0x9b) == 2 ? 1 : 0;
}

void zoom_save_camera(uint32_t game_window)
{
    uint32_t map_win = game_window ? RD(game_window + 0xd9) : 0;
    if (!map_win)
        return;
    const View *v = find(map_win, false);
    int mw = 0, mh = 0;
    double ox = 0, oy = 0;
    int p = 100;
    if (v && v->w > 0 && v->h > 0) {
        mw = map_w(v);
        mh = map_h(v);
        ox = v->ox;
        oy = v->oy;
        p = percent(v);
    } else {
        uint32_t surf = RD(map_win + 0x1b);
        if (!surf)
            return;
        mw = (int16_t)RW(surf + 0x10);
        mh = (int16_t)RW(surf + 0x12);
    }
    int slot = cam_slot(game_window);
    saved_cam[slot].x = (int32_t)RD(map_win + 0x29) + (int32_t)floor(ox + (mw * 100.0 / p) / 2.0 + 0.5);
    saved_cam[slot].y = (int32_t)RD(map_win + 0x2d) + (int32_t)floor(oy + (mh * 100.0 / p) / 2.0 + 0.5);
    saved_cam[slot].valid = true;
}

/* The pause lays a widget over the game window that sends every pixel
 * under it twice through the darkening table (0x44691c, 0x44f4dc), the
 * key included, which hid the map. While the map is separate, the table
 * leaves the key alone and the map is darkened on its way to the screen. */
static struct {
    uint32_t bytes;             /* guest address of the table we changed */
    uint8_t key_was;
} shade;

static uint32_t shade_bytes(void)
{
    uint32_t obj = RD(SHADE_TABLE);
    return obj ? RD(obj + 6) : 0;
}

static void shade_keep_key(bool on)
{
    uint32_t t = shade_bytes();
    if (shade.bytes && shade.bytes != t)
        shade.bytes = 0;        /* a new table; the old one is gone */
    if (on && !shade.bytes && t) {
        shade.bytes = t;
        shade.key_was = RB(t + MAP_KEY_BYTE);
        WB(t + MAP_KEY_BYTE, MAP_KEY_BYTE);
    } else if (!on && shade.bytes) {
        WB(shade.bytes + MAP_KEY_BYTE, shade.key_was);
        shade.bytes = 0;
    }
}

static bool paused_shade(uint8_t lut[256])
{
    uint32_t t = shade_bytes();
    if (!RW(PAUSED) || !t)
        return false;
    uint8_t once[256];
    memcpy(once, MEM + t, 256);
    if (shade.bytes == t)
        once[MAP_KEY_BYTE] = shade.key_was;
    for (int i = 0; i < 256; i++)
        lut[i] = once[once[i]];
    return true;
}

/* Restores the game's original terrain and output bitmaps on `v->hr_view` so
 * switching back to Match UI or destroying the game window always frees
 * game-owned heap objects. */
static void restore_hr_view(View *v)
{
    shade_keep_key(false);
    if (!v || !v->hr_installed)
        return;
    uint32_t view = v->hr_view;
    if (view && dpmi_in_heap(view, 0x50)) {
        WW(view + 0x1c, 0);
        WW(view + 0x1e, 0);
        memcpy(MEM + view + 0x22, v->orig_rect22, 8);
        WD(view + 0x2a, v->orig_terrain);
        memcpy(MEM + view + 0x2e, v->orig_rect2e, 8);
        WD(view + 0x36, v->orig_out36);
        memcpy(MEM + view + 0x3a, v->orig_rect3a, 8);
        WD(view + 0x42, v->orig_out42);
        WD(view + 0x46, v->orig_area);
        WB(view + 0x4f, 1);
    }
    v->hr_installed = false;
    v->hr_inited = false;
    v->hr_view = 0;
}

void zoom_restore_view(uint32_t game_window)
{
    uint32_t map_win = game_window ? RD(game_window + 0xd9) : 0;
    if (!map_win)
        return;
    View *v = find(map_win, false);
    if (v)
        restore_hr_view(v);
}

/* Window +0x1b is the buffer's bitmap: size at +0x10, row length at +0x18,
 * pixel data object at +0x14 whose data pointer is at +9. */
static void update_geometry(View *v)
{
    uint32_t surf = RD(v->window + 0x1b);
    if (!surf)
        return;
    int w = (int16_t)RW(surf + 0x10), h = (int16_t)RW(surf + 0x12), pitch = (int16_t)RW(surf + 0x18);
    uint32_t pixels = RD(RD(surf + 0x14) + 9);
    if (w != v->w || h != v->h || pitch != v->pitch || pixels != v->pixels) {
        restore_hr_view(v);
        v->w = w;
        v->h = h;
        v->pitch = pitch;
        v->pixels = pixels;
        free(v->copy);
        v->copy = malloc((size_t)pitch * h);
        v->zoomed = false;
        v->ui_keyed = false;
        v->hr_inited = false;
        v->prev_map_w = w;
        v->prev_map_h = h;
        v->pending_hr_us = 0;
        v->ox = v->oy = 0;
    }
    int hr_w = 0, hr_h = 0;
    bool want_hr = target_hr_size(v->window, v->w, v->h, &hr_w, &hr_h);
    if (v->hr_inited && resolution_resize_pending()) {
        /* A full live screen rebuild is pending; skip an intermediate map
         * reallocation that will be replaced right away. */
        update_drag_percent(v);
        return;
    }
    if (want_hr != v->hr_active || (want_hr && (hr_w != v->hr_w || hr_h != v->hr_h))) {
        /* While already running in-match, wait briefly for a drag-resize to
         * settle so dragging a window border does not rebuild every pixel. */
        if (v->hr_inited) {
            uint64_t now = host_time_us();
            if (!v->pending_hr_us || want_hr != v->pending_hr_active ||
                hr_w != v->pending_hr_w || hr_h != v->pending_hr_h) {
                v->pending_hr_active = want_hr;
                v->pending_hr_w = hr_w;
                v->pending_hr_h = hr_h;
                v->pending_hr_us = now;
                update_drag_percent(v);
                return;
            }
            if (now - v->pending_hr_us < 120000) {
                update_drag_percent(v);
                return;
            }
        }
        v->pending_hr_us = 0;
        int old_mw = map_w(v), old_mh = map_h(v);
        if (v->hr_active && !want_hr)
            restore_hr_view(v);
        v->hr_active = want_hr;
        v->hr_w = hr_w;
        v->hr_h = hr_h;
        v->hr_inited = false;
        v->ui_keyed = false;
        v->zoomed = false;
        if (old_mw > 0 && old_mh > 0 && percent(v) > 100) {
            double new_mw = map_w(v), new_mh = map_h(v);
            double old_cx = v->ox + (old_mw * 100.0 / percent(v)) / 2.0 - old_mw / 2.0;
            double old_cy = v->oy + (old_mh * 100.0 / percent(v)) / 2.0 - old_mh / 2.0;
            v->ox = new_mw / 2.0 + old_cx - (new_mw * 100.0 / percent(v)) / 2.0;
            v->oy = new_mh / 2.0 + old_cy - (new_mh * 100.0 / percent(v)) / 2.0;
            clamp_origin(v);
        } else {
            v->ox = v->oy = 0;
        }
        WW(v->window + 0x39, 1);    /* trigger a fresh render */
        if (want_hr)
            INFO("map: high-res %dx%d inside UI viewport %dx%d", hr_w, hr_h, v->w, v->h);
    } else {
        v->pending_hr_us = 0;
    }
    update_drag_percent(v);
}

/* In high-res mode, the UI map bitmap carries MAP_KEY_BYTE everywhere the
 * map shows through. Clearing the top-right status icon strip each frame
 * lets the game's pause/speed/cheat icons draw and vanish cleanly on top of
 * the UI layer. */
static void key_ui_buffer(View *v)
{
    if (!v->pixels || v->w <= 0 || v->h <= 0)
        return;
    if (!v->ui_keyed) {
        memset(MEM + v->pixels, MAP_KEY_BYTE, (size_t)v->pitch * v->h);
        v->ui_keyed = true;
        return;
    }
    int strip_w = v->w < 180 ? v->w : 180;
    int strip_h = v->h < 72 ? v->h : 72;
    int x0 = v->w - strip_w;
    for (int y = 0; y < strip_h; y++)
        memset(MEM + v->pixels + (size_t)y * v->pitch + x0, MAP_KEY_BYTE, (size_t)strip_w);
}

static void enlarge(View *v)
{
    static int *xmap;
    static int xmap_len;
    if (xmap_len < v->w) {
        xmap = realloc(xmap, sizeof *xmap * (size_t)v->w);
        xmap_len = v->w;
    }
    double step = 100.0 / percent(v);
    double ox = v->ox, oy = v->oy;
    /* the camera's fraction goes in here in whole buffer pixels; what is
     * left below one is shown by the runtime (smooth scrolling) */
    v->sub_x = v->sub_y = 0;
    if (patch_on(P_SMOOTH_SCROLL)) {
        double gx = (v->ox + v->fx) / step, gy = (v->oy + v->fy) / step;
        /* the zoom's own origin is fractional too; a position a hair below
         * a whole pixel counts as that pixel, or the rows would flicker */
        double ix = floor(gx + 1e-3), iy = floor(gy + 1e-3);
        double nx = ix * step, ny = iy * step;
        if (nx >= 0 && nx <= v->w - v->w * step) {
            ox = nx;
            v->sub_x = gx > ix ? gx - ix : 0;
        }
        if (ny >= 0 && ny <= v->h - v->h * step) {
            oy = ny;
            v->sub_y = gy > iy ? gy - iy : 0;
        }
    }
    for (int x = 0; x < v->w; x++)
        xmap[x] = (int)(ox + x * step);
    uint8_t *dst = MEM + v->pixels;
    int prev = -1;
    for (int y = 0; y < v->h; y++) {
        int sy = (int)(oy + y * step);
        uint8_t *d = dst + (size_t)y * v->pitch;
        if (sy == prev) {
            memcpy(d, d - v->pitch, (size_t)v->w);
            continue;
        }
        const uint8_t *src = v->copy + (size_t)sy * v->pitch;
        for (int x = 0; x < v->w; x++)
            d[x] = src[xmap[x]];
        prev = sy;
    }
}

/* One wheel step changes the zoom by one level. The map point under the
 * pointer stays under it; without the pointer on the map, the middle does. */
static void apply_wheel(View *v, int steps)
{
    int level = v->level + steps;
    level = level < 0 ? 0 : level >= NLEVELS ? NLEVELS - 1 : level;
    if (level == v->level)
        return;
    int x0, y0, px, py;
    origin(v, &x0, &y0);
    double rx = v->w / 2.0, ry = v->h / 2.0;
    if (input_game_pointer(&px, &py) && px >= x0 && py >= y0 && px < x0 + v->w && py < y0 + v->h) {
        rx = px - x0;
        ry = py - y0;
    }
    double bx = v->ox + rx * map_per_ui_x(v), by = v->oy + ry * map_per_ui_y(v);
    v->level = level;
    v->ox = bx - rx * map_per_ui_x(v);
    v->oy = by - ry * map_per_ui_y(v);
    clamp_origin(v);
    update_drag_percent(v);
    settings_set("zoom", percent(v));
    if (!v->hr_active)
        WW(v->window + 0x39, 1);    /* render again (GPU crops directly in high-res mode) */
}

static bool has_pointer(const View *v)
{
    int x0, y0, px, py;
    /* a view not drawn lately belongs to a closed window or an earlier
     * game, whose memory the game may have freed and used again */
    if (!v->window || host_time_us() - v->drawn_us >= 200000 || pointer_on_other()
        || !input_game_pointer(&px, &py))
        return false;
    origin(v, &x0, &y0);
    return px >= x0 && py >= y0 && px < x0 + v->w && py < y0 + v->h;
}

static void submit_hr_layer(const View *v, bool smooth)
{
    int x0, y0;
    origin(v, &x0, &y0);
    double vw = (double)v->hr_w * 100.0 / percent(v);
    double vh = (double)v->hr_h * 100.0 / percent(v);
    double sx = v->ox + (smooth ? v->fx : 0.0);
    double sy = v->oy + (smooth ? v->fy : 0.0);
    if (sx < 0) sx = 0;
    if (sy < 0) sy = 0;
    if (sx > v->hr_w - vw) sx = v->hr_w - vw;
    if (sy > v->hr_h - vh) sy = v->hr_h - vh;

    VideoMapLayer layer = {
        .x = x0, .y = y0, .w = v->w, .h = v->h,
        .pixels = hr_out.pixels,
        .map_w = v->hr_w, .map_h = v->hr_h, .pitch = v->hr_w,
        .src_x = (float)sx, .src_y = (float)sy,
        .src_w = (float)vw, .src_h = (float)vh,
        .key = MAP_KEY_BYTE,
    };
    uint64_t now = host_time_us();
    for (int i = 0; i < 4 && layer.nexcl < VIDEO_MAP_EXCL; i++) {
        if (others[i].seen_us && now - others[i].seen_us < 200000 && others[i].w > 0 && others[i].h > 0) {
            layer.excl[layer.nexcl][0] = others[i].x;
            layer.excl[layer.nexcl][1] = others[i].y;
            layer.excl[layer.nexcl][2] = others[i].w;
            layer.excl[layer.nexcl][3] = others[i].h;
            layer.nexcl++;
        }
    }
    /* Windows draw over the map with any colour, the key included (the
     * minimap shows Wasteland's terrain), so each open window stays opaque.
     * The game window keeps them in a list at +0x40: head at +8, nodes of
     * window (+0) and next (+4). */
    uint32_t list = RD(v->window + 0xc) + 0x40;
    uint32_t node = RD(list + 8);
    for (int k = 0; node && k < 64 && layer.nexcl < VIDEO_MAP_EXCL; k++, node = RD(node + 4)) {
        uint32_t win = RD(node);
        int wx, wy, ww, wh;
        if (!win)
            continue;
        screen_pos(win, &wx, &wy);
        ww = (int16_t)RW(win + 8);
        wh = (int16_t)RW(win + 0xa);
        if (ww <= 0 || wh <= 0)
            continue;
        layer.excl[layer.nexcl][0] = wx;
        layer.excl[layer.nexcl][1] = wy;
        layer.excl[layer.nexcl][2] = ww;
        layer.excl[layer.nexcl][3] = wh;
        layer.nexcl++;
    }
    layer.remap_on = paused_shade(layer.remap);
    video_frame_map(&layer);
}

/* Map view drawing: renders if +0x39 says so, adds icons, copies out */
MOD_REPLACE(FN_MAP_DRAW)
{
    if (!is_main(EAX)) {
        note_other(EAX);
        View *saved = cur;
        cur = NULL;
        MOD_ORIGINAL(FN_MAP_DRAW);
        cur = saved;
        return;
    }
    seafaring_frame();
    discord_frame();
    View *v = find(EAX, true);
    v->drawn_us = host_time_us();
    update_geometry(v);
    if (v->w > 0)
        camera_frame(v->window, map_per_ui_x(v), has_pointer(v));
    /* smooth scrolling: a changed fraction needs a new enlargement when
     * zoomed in; at 100% (or in high-res mode) the runtime alone shifts
     * the picture */
    double fx = 0, fy = 0;
    bool smooth = patch_on(P_SMOOTH_SCROLL);
    if (smooth)
        camera_fraction(v->window, &fx, &fy);
    if (!v->hr_active && percent(v) > 100 && (fx != v->fx || fy != v->fy))
        WW(v->window + 0x39, 1);
    v->fx = fx;
    v->fy = fy;
    /* the wheel zooms the view under the pointer, or this one if the
     * pointer is on neither; switched off on the ReSettlered II page it
     * leaves the view at 100% */
    pending += input_take_wheel();
    if (pointer_on_other())
        pending = 0;
    if (!patch_on(P_WHEEL_ZOOM)) {
        pending = 0;
        if (v->level && v->w > 0)
            apply_wheel(v, -v->level);
    }
    const View *other = v == &views[0] ? &views[1] : &views[0];
    if (pending && v->w > 0 && (has_pointer(v) || !has_pointer(other))) {
        apply_wheel(v, pending);
        pending = 0;
    }
    if (v->hr_active)
        key_ui_buffer(v);
    shade_keep_key(v->hr_active);
    View *saved = cur;
    cur = v;
    MOD_ORIGINAL(FN_MAP_DRAW);
    cur = saved;
    if (v->hr_active && v->hr_inited && v->w > 0) {
        submit_hr_layer(v, smooth);
    } else {
        video_frame_map(NULL);
        if (smooth && v->w > 0) {
            int x0, y0;
            origin(v, &x0, &y0);
            double dx = percent(v) > 100 ? v->sub_x : fx, dy = percent(v) > 100 ? v->sub_y : fy;
            video_frame_shift(x0, y0, v->w, v->h, (float)dx, (float)dy, v->pixels, v->pitch);
        }
    }
}

/* The landscape renderer, called by 0x448b58: EAX view, EDX &scroll_x, EBX &scroll_y */
MOD_REPLACE(FN_RENDER_MAP)
{
    View *v = cur;
    if (v && v->hr_active && v->hr_w > 0 && v->hr_h > 0) {
        uint32_t view = EAX;
        uint32_t scroll_x_ptr = EDX, scroll_y_ptr = EBX;
        if (!v->hr_installed || v->hr_view != view) {
            if (v->hr_installed)
                restore_hr_view(v);
            uint32_t orig_terrain = RD(view + 0x2a);
            uint32_t orig_out36 = RD(view + 0x36);
            uint32_t orig_out42 = RD(view + 0x42);
            if (!orig_terrain || !orig_out42)
                goto normal_render;
            v->hr_view = view;
            v->orig_terrain = orig_terrain;
            v->orig_out36 = orig_out36;
            v->orig_out42 = orig_out42;
            v->orig_area = RD(view + 0x46);
            memcpy(v->orig_rect22, MEM + view + 0x22, 8);
            memcpy(v->orig_rect2e, MEM + view + 0x2e, 8);
            memcpy(v->orig_rect3a, MEM + view + 0x3a, 8);
            v->hr_installed = true;
            v->hr_inited = false;
        }
        /* Keep hr_terrain and hr_out installed on `view` between frames so
         * partial terrain updates outside FN_RENDER_MAP (building/upgrading
         * roads, lifting fog of war, border updates via 0x47700f) draw
         * directly into hr_terrain instead of the unused orig_terrain. */
        if (!v->hr_inited) {
            prepare_guest_bmp(&hr_terrain, v->orig_terrain, v->hr_w, v->hr_h);
            prepare_guest_bmp(&hr_out, v->orig_out42, v->hr_w, v->hr_h);
            WW(view + 0x1c, 0);
            WW(view + 0x1e, 0);
            WW(view + 0x22, 0); WW(view + 0x24, 0);
            WW(view + 0x26, (uint16_t)v->hr_w); WW(view + 0x28, (uint16_t)v->hr_h);
            WD(view + 0x2a, hr_terrain.bmp_obj);
            WW(view + 0x2e, 0); WW(view + 0x30, 0);
            WW(view + 0x32, (uint16_t)v->hr_w); WW(view + 0x34, (uint16_t)v->hr_h);
            WD(view + 0x36, hr_out.bmp_obj);
            WW(view + 0x3a, 0); WW(view + 0x3c, 0);
            WW(view + 0x3e, (uint16_t)v->hr_w); WW(view + 0x40, (uint16_t)v->hr_h);
            WD(view + 0x42, hr_out.bmp_obj);
            WD(view + 0x46, (uint32_t)v->hr_w * (uint32_t)v->hr_h);

            /* Keep the same world point centered when switching map buffer
             * size (on initial match entry or a live window resize). */
            int slot = cam_slot(RD(v->window + 0xc));
            if (saved_cam[slot].valid) {
                WD(scroll_x_ptr, (uint32_t)(saved_cam[slot].x - v->hr_w / 2));
                WD(scroll_y_ptr, (uint32_t)(saved_cam[slot].y - v->hr_h / 2));
                if (percent(v) > 100) {
                    v->ox = (v->hr_w - v->hr_w * 100.0 / percent(v)) / 2.0;
                    v->oy = (v->hr_h - v->hr_h * 100.0 / percent(v)) / 2.0;
                    clamp_origin(v);
                }
                saved_cam[slot].valid = false;
            } else {
                int32_t sx = (int32_t)RD(scroll_x_ptr) - (v->hr_w - v->prev_map_w) / 2;
                int32_t sy = (int32_t)RD(scroll_y_ptr) - (v->hr_h - v->prev_map_h) / 2;
                WD(scroll_x_ptr, (uint32_t)sx);
                WD(scroll_y_ptr, (uint32_t)sy);
            }
            v->prev_map_w = v->hr_w;
            v->prev_map_h = v->hr_h;
            WB(view + 0x4f, 1);     /* force full terrain render into hr_terrain */
        }

        /* Ensure any temporary sub-bitmap created during rendering sees
         * clipping bounds at least as large as the high-res map. */
        uint32_t scr = RD(SCREEN);
        uint16_t scr_w = scr ? RW(scr + 4) : 0, scr_h = scr ? RW(scr + 6) : 0;
        if (scr) {
            if (scr_w < v->hr_w) WW(scr + 4, (uint16_t)v->hr_w);
            if (scr_h < v->hr_h) WW(scr + 6, (uint16_t)v->hr_h);
        }

        MOD_ORIGINAL(FN_RENDER_MAP);

        if (scr) {
            WW(scr + 4, scr_w);
            WW(scr + 6, scr_h);
        }
        v->hr_inited = true;
        return;
    }
normal_render:;
    int slot = v ? cam_slot(RD(v->window + 0xc)) : 0;
    if (v && saved_cam[slot].valid) {
        WD(EDX, (uint32_t)(saved_cam[slot].x - v->w / 2));
        WD(EBX, (uint32_t)(saved_cam[slot].y - v->h / 2));
        if (percent(v) > 100) {
            v->ox = (v->w - v->w * 100.0 / percent(v)) / 2.0;
            v->oy = (v->h - v->h * 100.0 / percent(v)) / 2.0;
            clamp_origin(v);
        }
        v->prev_map_w = v->w;
        v->prev_map_h = v->h;
        WB(EAX + 0x4f, 1);
        saved_cam[slot].valid = false;
    } else if (v && (v->prev_map_w != v->w || v->prev_map_h != v->h)) {
        int32_t sx = (int32_t)RD(EDX) - (v->w - v->prev_map_w) / 2;
        int32_t sy = (int32_t)RD(EBX) - (v->h - v->prev_map_h) / 2;
        WD(EDX, (uint32_t)sx);
        WD(EBX, (uint32_t)sy);
        v->prev_map_w = v->w;
        v->prev_map_h = v->h;
        WB(EAX + 0x4f, 1);
    }
    if (v && v->zoomed)
        memcpy(MEM + v->pixels, v->copy, (size_t)v->pitch * v->h);
    MOD_ORIGINAL(FN_RENDER_MAP);
    if (!v || !v->copy)
        return;
    v->zoomed = false;
    if (percent(v) == 100)
        return;
    memcpy(v->copy, MEM + v->pixels, (size_t)v->pitch * v->h);
    enlarge(v);
    v->zoomed = true;
}

/* Map view events: EAX window, ECX event, BX type. Types 1, 2 and 8 carry
 * the pointer's screen position at +0x11/+0x13; 4 is the right button's
 * press, which starts the game's drag scrolling, 5 its release. */
MOD_REPLACE(FN_MAP_EVENT)
{
    View *v = find(EAX, false);
    uint32_t window = EAX, ev = ECX;
    int type = BX;
    if (type == 4 && input_drag_board()) {
        /* the press goes through (the window takes the pointer), but the
         * scrolling it starts is left to camera.c's grab */
        MOD_ORIGINAL(FN_MAP_EVENT);
        WW(window + MAP_RIGHT_DRAG, 0);
        return;
    }
    if (!v || (!v->hr_active && percent(v) == 100) || (type != 1 && type != 2 && type != 8)) {
        MOD_ORIGINAL(FN_MAP_EVENT);
        return;
    }
    int x0, y0;
    origin(v, &x0, &y0);
    uint16_t sx = RW(ev + 0x11), sy = RW(ev + 0x13);
    double rx = (int16_t)sx - x0, ry = (int16_t)sy - y0;
    WW(ev + 0x11, (uint16_t)(x0 + (int)floor(v->ox + rx * map_per_ui_x(v))));
    WW(ev + 0x13, (uint16_t)(y0 + (int)floor(v->oy + ry * map_per_ui_y(v))));
    MOD_ORIGINAL(FN_MAP_EVENT);
    WW(ev + 0x11, sx);
    WW(ev + 0x13, sy);
}
