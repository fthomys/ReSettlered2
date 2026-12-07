/* Zooming into the map with the mouse wheel.
 *
 * The map view (a window with vtable 0x5b496c, drawn by 0x448b58) renders
 * the landscape into its own 8-bit buffer through 0x477388, draws a few
 * icons on top and lets the window system copy the buffer to the screen.
 * Right after the renderer, this file enlarges a part of the buffer in
 * place, so the landscape and everything on it grows while the windows,
 * the frame and the pointer keep their size. The game still renders the
 * whole view at its own scale, so zooming shows less of the map, never
 * more: 100% is the farthest out.
 *
 * The renderer may build on what it left in the buffer, so the buffer gets
 * its unzoomed content back before every render. Mouse events on the map
 * are moved to the spot the enlarged picture shows under the pointer, and
 * right-drag scrolling slows down by the zoom so the map still follows the
 * mouse. Zoom is per map view (split screen has two); the last level used
 * is remembered in the runtime's settings.ini.
 *
 * Only the game window's own map view is zoomed. The observation window
 * and one other dialog have map views of the same class, and the game already
 * enlarges the observation window by itself (it has its own magnifier), so
 * zooming it as well showed everything far too close. Those views are left
 * as the game draws them, and while the pointer is on one of their windows
 * the wheel and the middle button do nothing to the map behind it. */
#include <stdlib.h>
#include <string.h>

#include <math.h>

#include "features.h"
#include "host.h"
#include "patchlist.h"

MOD("zoom", NULL);

static const int levels[] = {100, 125, 150, 175, 200, 250, 300, 400, 500, 600};
#define NLEVELS (int)(sizeof levels / sizeof levels[0])

typedef struct {
    uint32_t window;
    uint32_t pixels;            /* guest address of the buffer */
    int w, h, pitch;
    uint8_t *copy;              /* the renderer's unzoomed picture */
    bool zoomed;                /* the buffer holds the enlarged picture */
    int level;
    double ox, oy;              /* top left of the shown part, buffer pixels */
    double fx, fy;              /* camera_fraction at the last render, map pixels */
    double sub_x, sub_y;        /* what enlarge left of it, in buffer pixels */
    uint64_t drawn_us;          /* when FN_MAP_DRAW last drew it */
} View;

static View views[2];
static View *cur;               /* the view being drawn */
static int pending;             /* wheel steps not applied yet */
static uint64_t covered_us;     /* when the pointer was last on another view's window */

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

/* Called while the game draws another map view: notes whether the pointer
 * is on the window around it (title, buttons and all). The note lapses
 * once the window is no longer drawn, that is, once it is closed. */
static void note_other(uint32_t window)
{
    uint32_t frame = RD(window + 0xc);
    int x, y, px, py;
    if (!frame || !input_game_pointer(&px, &py))
        return;
    screen_pos(frame, &x, &y);
    if (px >= x && py >= y && px < x + (int16_t)RW(frame + 8) && py < y + (int16_t)RW(frame + 0xa))
        covered_us = host_time_us();
}

static bool pointer_on_other(void)
{
    return covered_us && host_time_us() - covered_us < 200000;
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

/* Window +0x1b is the buffer's bitmap: size at +0x10, row length at +0x18,
 * pixel data object at +0x14 whose data pointer is at +9. */
static void update_geometry(View *v)
{
    uint32_t surf = RD(v->window + 0x1b);
    if (!surf)
        return;
    int w = (int16_t)RW(surf + 0x10), h = (int16_t)RW(surf + 0x12), pitch = (int16_t)RW(surf + 0x18);
    uint32_t pixels = RD(RD(surf + 0x14) + 9);
    if (w == v->w && h == v->h && pitch == v->pitch && pixels == v->pixels)
        return;
    v->w = w;
    v->h = h;
    v->pitch = pitch;
    v->pixels = pixels;
    free(v->copy);
    v->copy = malloc((size_t)pitch * h);
    v->zoomed = false;
    v->ox = v->oy = 0;
}

static void clamp_origin(View *v)
{
    double vw = v->w * 100.0 / percent(v), vh = v->h * 100.0 / percent(v);
    v->ox = v->ox < 0 ? 0 : v->ox > v->w - vw ? v->w - vw : v->ox;
    v->oy = v->oy < 0 ? 0 : v->oy > v->h - vh ? v->h - vh : v->oy;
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
    /* the camera's fraction goes in here in whole buffer pixels; what is
     * left below one is shown by the runtime (smooth scrolling) */
    double ox = v->ox, oy = v->oy;
    v->sub_x = v->sub_y = 0;
    if (patch_on(P_SMOOTH_SCROLL)) {
        /* the zoom's own origin is fractional too; a position a hair below
         * a whole pixel counts as that pixel, or the rows would flicker */
        double gx = (v->ox + v->fx) / step, gy = (v->oy + v->fy) / step;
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
    double bx = v->ox + rx * 100.0 / percent(v), by = v->oy + ry * 100.0 / percent(v);
    v->level = level;
    v->ox = bx - rx * 100.0 / percent(v);
    v->oy = by - ry * 100.0 / percent(v);
    clamp_origin(v);
    input_drag_percent = 100 * 100 / percent(v);
    settings_set("zoom", percent(v));
    WW(v->window + 0x39, 1);    /* render again */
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
        camera_frame(v->window, percent(v), has_pointer(v));
    /* smooth scrolling: a changed fraction needs a new enlargement when
     * zoomed in; at 100% the runtime alone shifts the picture */
    double fx = 0, fy = 0;
    bool smooth = patch_on(P_SMOOTH_SCROLL);
    if (smooth)
        camera_fraction(v->window, &fx, &fy);
    if (percent(v) > 100 && (fx != v->fx || fy != v->fy))
        WW(v->window + 0x39, 1);
    v->fx = fx;
    v->fy = fy;
    /* the wheel zooms the view under the pointer, or this one if the
     * pointer is on neither; switched off on the ReSettlered II page it
     * leaves the view at 100% */
    pending += input_take_wheel();
    if (pointer_on_other())
        pending = 0;
    if (!settings_get("wheel_zoom", 1)) {
        pending = 0;
        if (v->level && v->w > 0)
            apply_wheel(v, -v->level);
    }
    const View *other = v == &views[0] ? &views[1] : &views[0];
    if (pending && v->w > 0 && (has_pointer(v) || !has_pointer(other))) {
        apply_wheel(v, pending);
        pending = 0;
    }
    View *saved = cur;
    cur = v;
    MOD_ORIGINAL(FN_MAP_DRAW);
    cur = saved;
    if (smooth && v->w > 0) {
        int x0, y0;
        origin(v, &x0, &y0);
        double dx = percent(v) > 100 ? v->sub_x : fx, dy = percent(v) > 100 ? v->sub_y : fy;
        video_frame_shift(x0, y0, v->w, v->h, (float)dx, (float)dy, v->pixels, v->pitch);
    }
}

/* The landscape renderer, called by 0x448b58 */
MOD_REPLACE(FN_RENDER_MAP)
{
    View *v = cur;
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
    if (!v || percent(v) == 100 || (type != 1 && type != 2 && type != 8)) {
        MOD_ORIGINAL(FN_MAP_EVENT);
        return;
    }
    int x0, y0;
    origin(v, &x0, &y0);
    uint16_t sx = RW(ev + 0x11), sy = RW(ev + 0x13);
    double rx = (int16_t)sx - x0, ry = (int16_t)sy - y0;
    WW(ev + 0x11, (uint16_t)(x0 + (int)(v->ox + rx * 100.0 / percent(v))));
    WW(ev + 0x13, (uint16_t)(y0 + (int)(v->oy + ry * 100.0 / percent(v))));
    MOD_ORIGINAL(FN_MAP_EVENT);
    WW(ev + 0x11, sx);
    WW(ev + 0x13, sy);
}
