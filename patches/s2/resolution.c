/* Modern resolutions in the game's resolution menu.
 *
 * Optionen > "Bildschirm-Auflösung im Spiel" has buttons for 640*480,
 * 800*600 and 1024*768, made from a table of button descriptors. The
 * choice is an index 0-3 for VESA modes 0x101, 0x103, 0x105 and 0x107,
 * saved as one digit in SAVE\RES.DAT. Index 3 (1280x1024) works in the
 * game but never got a button. The runtime gives mode 0x107 the size in
 * video_custom_w/h (config "runtime_imm"); this file adds buttons for
 * modern sizes that all choose index 3, each with its own size. The size
 * is kept in SAVE\S2R_RES.TXT next to the game's digit.
 *
 * With the screen size known the buttons are the screen at 100% to 300%
 * (plus the full-height 480-line scale on phones when not in that list):
 * the game draws at the smaller size and the window scales it up, so a
 * large screen does not make everything tiny. Otherwise (headless) they
 * are common sizes. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "features.h"
#include "host.h"
#include "lang.h"
#include "menu.h"

#define DESC_SIZE    20         /* x, y, w, h, text, pad, style, item, help text */
#define ITEM_CUSTOM  0x2db9     /* menu item of index 3 */
#define TEXT_FIRST   0xd4       /* "640*480 Pixel"; index 3 shows TEXT_FIRST + 3 */
#define ITEM_OURS    0x3a00     /* menu items of the added buttons, unused by the game */
#define TEXT_OURS    0x3a00     /* their label text IDs */

#define SAVE_FILE "\\SAVE\\S2R_RES.TXT"

typedef struct {
    int w, h;
    int percent;                /* scale of the screen, 0 for a plain size */
    uint32_t label;             /* guest string */
} Size;

static const Size common[] = {
    {1280, 720, 0, 0}, {1600, 900, 0, 0}, {1920, 1080, 0, 0},
    {2560, 1080, 0, 0}, {2560, 1440, 0, 0}, {3440, 1440, 0, 0},
    {3840, 2160, 0, 0},
};
static const int scales[] = {100, 125, 150, 175, 200, 250, 300};

/* Up to 5 rows in two columns: on desktop the game's three buttons plus 7,
 * on Android up to 8 scale buttons (slot 0 replaces the 4:3 buttons). */
#define MAX_SIZES 8
static Size sizes[MAX_SIZES];
static int nsizes;
static uint32_t label_addrs[MAX_SIZES]; /* guest strings for added buttons */
static uint32_t custom_label;           /* guest string for index 3 */
static uint32_t descs;                  /* guest descriptors of the added buttons */
static Size custom;                     /* the size behind the game's index 3 */
static bool size_saved;                 /* the player chose one of ours before */
static int saved_res_dat = -1;          /* 0-3 from SAVE\RES.DAT, -1 if absent */
static uint32_t last_log_w, last_log_h;
static int last_log_sw, last_log_sh;

/* Live mid-match resize debounce */
static int pending_w, pending_h;
static uint64_t pending_since_us;
static bool force_live_resize;

#define LABEL_SIZE 32

/* The label in the game's current language. Labels are written each time
 * the game asks for one, since the language is only final once the game
 * has read its command line. */
static uint32_t label(const Size *z)
{
    char s[LABEL_SIZE];
    if (z->percent)
        snprintf(s, sizeof s, "%d*%d (%d%%)", z->w, z->h, z->percent);
    else
        snprintf(s, sizeof s, "%d*%d %s", z->w, z->h, lang(L_PIXELS));
    menu_set_string(z->label, LABEL_SIZE, s);
    return z->label;
}

static bool valid(int w, int h)
{
    return w >= 640 && h >= 480 && w <= VIDEO_MAX_W && h <= VIDEO_MAX_H;
}

static bool is_original(int w, int h)
{
    return (w == 640 && h == 480) || (w == 800 && h == 600) || (w == 1024 && h == 768);
}

static void add_size(int w, int h, int percent)
{
    if (!valid(w, h) || is_original(w, h) || nsizes == MAX_SIZES)
        return;
    for (int i = 0; i < nsizes; i++)
        if (sizes[i].w == w && sizes[i].h == h)
            return;
    sizes[nsizes++] = (Size){w, h, percent, 0};
}

/* Default dynamic_res to off when upgrading an existing setup that already
 * has a saved custom size in S2R_RES.TXT or an explicit 800x600 pick in
 * RES.DAT, so existing players do not lose their chosen resolution. */
int resolution_dynamic_default(void)
{
#ifdef __ANDROID__
    /* Phones never offer 4:3 modes; recover if an older run saved one. */
    if (saved_res_dat >= 0 && saved_res_dat < 3)
        return 1;
#endif
    return (!size_saved && saved_res_dat != 1) ? 1 : 0;
}

static bool is_dynamic(void)
{
    return !opt_res && settings_get("dynamic_res", resolution_dynamic_default()) != 0;
}

/* The live target surface to scale from: the window render target when
 * dynamic resolution is on (equals the display in fullscreen), or the
 * current monitor otherwise. */
static void target_surface(int *w, int *h)
{
    int sw = 0, sh = 0;
    if (is_dynamic())
        platform_output_size(&sw, &sh);
    if (sw <= 0 || sh <= 0)
        platform_display_size(&sw, &sh);
    if (sw <= 0 || sh <= 0) {
        sw = desktop_w;
        sh = desktop_h;
    }
    *w = sw;
    *h = sh;
}

/* Automatic UI scale for a surface height and display pixel density. */
static int auto_ui_scale(int src_h)
{
#ifdef __ANDROID__
    /* A phone: the game's own 480 lines, as wide as the screen, so windows
     * and buttons get the size a finger needs and the map the width of the
     * display. TinyCC gets __ANDROID__ from runtime/module_tcc.c. */
    return src_h > 480 ? src_h * 100 / 480 : 100;
#else
    int dens = platform_display_scale_pct();
    int d_pct = ((dens + 12) / 25) * 25;
    if (d_pct < 100) d_pct = 100;
    /* the whole-number scale that comes closest to 1080 lines */
    int h_pct = (src_h / 1080 > 1 ? src_h / 1080 : 1) * 100;
    return d_pct > h_pct ? d_pct : h_pct;
#endif
}

static int effective_ui_scale(int src_h)
{
    int ui_scale = opt_ui_scale ? opt_ui_scale : settings_get("ui_scale", 0);
    return ui_scale > 0 ? ui_scale : auto_ui_scale(src_h);
}

/* Surface size at a UI scale, preserving aspect ratio if clamping to the
 * 640x480 minimum or VIDEO_MAX_W x VIDEO_MAX_H maximum. Width stays a
 * multiple of 8 in case the renderer copies in larger units. */
static void compute_scaled(int src_w, int src_h, int percent, int *w, int *h)
{
    double s = percent / 100.0;
    double max_s = (double)src_w / 640.0 < (double)src_h / 480.0
                 ? (double)src_w / 640.0 : (double)src_h / 480.0;
    double min_s = (double)src_w / VIDEO_MAX_W > (double)src_h / VIDEO_MAX_H
                 ? (double)src_w / VIDEO_MAX_W : (double)src_h / VIDEO_MAX_H;
    if (s > max_s) s = max_s;
    if (s < min_s) s = min_s;
    if (s <= 0) s = 1.0;
    int rw = ((int)floor(src_w / s + 0.5)) & ~7;
    int rh = ((int)floor(src_h / s + 0.5)) & ~1;
    if (rw < 640) rw = 640;
    if (rh < 480) rh = 480;
    if (rw > VIDEO_MAX_W) rw = VIDEO_MAX_W;
    if (rh > VIDEO_MAX_H) rh = VIDEO_MAX_H;
    *w = rw;
    *h = rh;
}

/* The screen at a scale. The width stays a multiple of 8 in case the
 * renderer copies in larger units. Drops scales below 640x480 rather than
 * clamping duplicates in the resolution menu. */
static void scaled_from(int src_w, int src_h, int percent, int *w, int *h)
{
    *w = src_w * 100 / percent & ~7;
    *h = src_h * 100 / percent & ~1;
}

static int by_area(const void *a, const void *b)
{
    const Size *x = a, *y = b;
    return x->w * x->h - y->w * y->h;
}

static void load_res_dat(void)
{
    char path[1024];
    if (!dos_to_host("\\SAVE\\RES.DAT", path, sizeof path, true))
        return;
    FILE *f = fopen(path, "rb");
    if (!f)
        return;
    unsigned char c = 0;
    bool ok = fread(&c, 1, 1, f) == 1;
    fclose(f);
    if (ok && c >= '0' && c <= '3')
        saved_res_dat = (int)(c - '0');
}

static void load_size(void)
{
    char path[1024];
    if (!dos_to_host(SAVE_FILE, path, sizeof path, true))
        return;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    unsigned w, h;
    if (fscanf(f, "%ux%u", &w, &h) == 2 && valid((int)w, (int)h)) {
#ifdef __ANDROID__
        /* A phone keeps the lines and takes the screen's width, which is
         * not what it was when the size was saved on another phone, or
         * with the touch bar ReSettlered II once had beside the game. */
        int dw = 0, dh = 0;
        platform_display_size(&dw, &dh);
        if (dw >= 640 && dh >= 480) {
            int sw, sh;
            scaled_from(dw, dh, dh * 100 / (int)h, &sw, &sh);
            if (valid(sw, sh)) {
                w = (unsigned)sw;
                h = (unsigned)sh;
            }
        }
#endif
        video_custom_w = w;
        video_custom_h = h;
        size_saved = true;
    }
    fclose(f);
}

static void save_size(void)
{
    char path[1024];
    if (!dos_to_host(SAVE_FILE, path, sizeof path, false))
        return;
    FILE *f = fopen(path, "w");
    if (!f) {
        WARN("cannot write %s", path);
        return;
    }
    fprintf(f, "%ux%u\n", video_custom_w, video_custom_h);
    fclose(f);
}

static uint32_t text(uint32_t id, uint32_t ret)
{
    if (id >= TEXT_OURS && id < TEXT_OURS + (uint32_t)nsizes)
        return label(&sizes[id - TEXT_OURS]);
    if (id == TEXT_FIRST + 3)
        return label(&custom);
    if (ret == RET_MENU_INFO)
        return nsizes ? label(&sizes[nsizes - 1]) : 0;
    return 0;
}

static bool sync_dynamic_size(bool log_it)
{
    if (!is_dynamic())
        return false;
    int sw = 0, sh = 0;
    target_surface(&sw, &sh);
    if (sw <= 0 || sh <= 0)
        return false;
    int pct = effective_ui_scale(sh);
    int w, h;
    compute_scaled(sw, sh, pct, &w, &h);
    video_custom_w = (uint32_t)w;
    video_custom_h = (uint32_t)h;
    custom = (Size){w, h, pct, custom_label};
    if (log_it && (video_custom_w != last_log_w || video_custom_h != last_log_h ||
                   sw != last_log_sw || sh != last_log_sh)) {
        INFO("resolution: dynamic %dx%d for %dx%d (%d%% UI scale)", w, h, sw, sh, pct);
        last_log_w = video_custom_w;
        last_log_h = video_custom_h;
        last_log_sw = sw;
        last_log_sh = sh;
    }
    return true;
}

/* Validates that `cand` matches the DisplayManager struct layout (0x26
 * bytes): +0x00 SCREEN, +0x04 palette object, +0x08/+0x0c colour cyclers,
 * +0x14/+0x18 game windows (GAME_WINDOW_VTABLE), +0x1c/+0x1e window count
 * (1 or 2), +0x20/+0x22 resolution indices (0..3), +0x24 rebuild flag (0). */
static bool is_display_mgr(uint32_t cand, uint32_t scr, uint32_t game_window)
{
    if (!dpmi_in_heap(cand, 0x26))
        return false;
    if (RD(cand + 0x00) != scr)
        return false;
    uint32_t pal = RD(cand + 0x04), c1 = RD(cand + 0x08), c2 = RD(cand + 0x0c);
    if (!dpmi_in_heap(pal, 0x0a) || !dpmi_in_heap(c1, 0x1a) || !dpmi_in_heap(c2, 0x1a))
        return false;
    if (pal == c1 || pal == c2 || c1 == c2 || pal == scr || pal == game_window)
        return false;
    uint16_t n1 = RW(cand + 0x1c), n2 = RW(cand + 0x1e);
    uint16_t r1 = RW(cand + 0x20), r2 = RW(cand + 0x22);
    if ((n1 != 1 && n1 != 2) || n1 != n2 || r1 > 3 || r1 != r2 || RW(cand + 0x24) != 0)
        return false;
    uint32_t w1 = RD(cand + 0x14), w2 = RD(cand + 0x18);
    if (n1 == 1)
        return w1 == game_window && w2 == 0;
    return w1 && w2 && (w1 == game_window || w2 == game_window) &&
           dpmi_in_heap(w1, 4) && RD(w1) == GAME_WINDOW_VTABLE &&
           dpmi_in_heap(w2, 4) && RD(w2) == GAME_WINDOW_VTABLE;
}

/* Finds the game's DisplayManager object without adding a build-specific
 * global address: checks the global slot immediately before RES_CHOICE
 * first, then falls back to the active call stack, validating every field
 * through is_display_mgr(). */
static uint32_t find_display_mgr(uint32_t game_window, uint32_t esp, uint32_t ebp)
{
    uint32_t scr = RD(SCREEN);
    if (!scr || !game_window)
        return 0;
    uint32_t direct = RD(RES_CHOICE - 4);
    if (is_display_mgr(direct, scr, game_window))
        return direct;
    uint32_t lo = esp;
    uint32_t hi = esp + 0x1e0;
    if (ebp >= esp && ebp - esp < 0x40) {
        uint32_t main_ebp = RD(ebp);
        if (main_ebp > esp && main_ebp - esp < 0x400)
            hi = main_ebp + 0x80;
    }
    for (uint32_t sp = lo; sp + 4 <= hi; sp += 2) {
        uint32_t cand = RD(sp);
        if (is_display_mgr(cand, scr, game_window))
            return cand;
    }
    return 0;
}

static bool desired_live_ui_size(int *want_w, int *want_h, int *out_w, int *out_h)
{
    if (!is_dynamic()) {
        if (!force_live_resize || !valid((int)video_custom_w, (int)video_custom_h))
            return false;
        *want_w = (int)video_custom_w;
        *want_h = (int)video_custom_h;
        if (out_w || out_h)
            platform_output_size(out_w, out_h);
        return true;
    }
    int ow = 0, oh = 0;
    platform_output_size(&ow, &oh);
    if (ow <= 0 || oh <= 0)
        return false;
    compute_scaled(ow, oh, effective_ui_scale(oh), want_w, want_h);
    if (out_w) *out_w = ow;
    if (out_h) *out_h = oh;
    return true;
}

bool resolution_resize_pending(void)
{
    int ww, wh;
    uint32_t scr = RD(SCREEN);
    if (!scr || !desired_live_ui_size(&ww, &wh, NULL, NULL))
        return false;
    return ww != (int16_t)RW(scr + 4) || wh != (int16_t)RW(scr + 6);
}

bool resolution_live_resize(uint32_t game_window, uint32_t esp, uint32_t ebp)
{
    uint32_t scr = RD(SCREEN);
    int ww, wh, ow, oh;
    if (!scr || !desired_live_ui_size(&ww, &wh, &ow, &oh)) {
        pending_since_us = 0;
        return false;
    }
    int scr_w = (int16_t)RW(scr + 4), scr_h = (int16_t)RW(scr + 6);
    if (ww == scr_w && wh == scr_h) {
        pending_since_us = 0;
        force_live_resize = false;
        return false;
    }
    uint64_t now = host_time_us();
    if (!pending_since_us || ww != pending_w || wh != pending_h) {
        pending_w = ww;
        pending_h = wh;
        pending_since_us = now;
        return false;
    }
    /* Wait briefly for a window border drag to settle before rebuilding. */
    if (now - pending_since_us < 150000)
        return false;
    uint32_t mgr = find_display_mgr(game_window, esp, ebp);
    if (!mgr)
        return false;
    zoom_save_camera(RD(mgr + 0x14));
    if (RD(mgr + 0x18))
        zoom_save_camera(RD(mgr + 0x18));
    WW(RES_CHOICE, 3);
    WW(mgr + 0x20, 3);
    WW(mgr + 0x22, 0xffff);
    WW(mgr + 0x24, 1);
    pending_since_us = 0;
    force_live_resize = false;
    INFO("resolution: live resize %dx%d -> %dx%d (window %dx%d)",
         scr_w, scr_h, ww, wh, ow, oh);
    return true;
}

static void before_custom_mode(void)
{
    sync_dynamic_size(true);
}

/* Rebuilds the menu's size buttons and descriptors for the current window or
 * display, reusing the guest memory allocated once in init(). */
static void rebuild_sizes(void)
{
    int sw = 0, sh = 0;
    target_surface(&sw, &sh);
    /* A screen larger than the largest size still counts: a 5K monitor or
     * a scaled Retina display (3420x2214 behind 1710x1107 points) gets its
     * smaller scales, add_size() drops the ones that do not fit. */
    bool screen = sw >= 640 && sh >= 480;
    nsizes = 0;
    if (screen) {
        for (unsigned k = 0; k < sizeof scales / sizeof scales[0]; k++) {
            int w, h;
            scaled_from(sw, sh, scales[k], &w, &h);
            add_size(w, h, scales[k]);
        }
#ifdef __ANDROID__
        /* Ensure the maximum 480-line phone scale (e.g. 225% on 1080p) appears
         * even when it falls between the fixed percentage steps. */
        int auto_pct = auto_ui_scale(sh);
        if (auto_pct > 100) {
            int w, h;
            compute_scaled(sw, sh, auto_pct, &w, &h);
            add_size(w, h, auto_pct);
        }
#endif
    } else {
        for (unsigned k = 0; k < sizeof common / sizeof common[0]; k++)
            add_size(common[k].w, common[k].h, 0);
    }
    add_size((int)video_custom_w, (int)video_custom_h, 0);
    qsort(sizes, (size_t)nsizes, sizeof sizes[0], by_area);
    int current = 0;
    for (int i = 0; i < nsizes; i++) {
        sizes[i].label = label_addrs[i];
        if (sizes[i].w == (int)video_custom_w && sizes[i].h == (int)video_custom_h)
            current = sizes[i].percent;
    }
    if (!current && is_dynamic() && screen)
        current = effective_ui_scale(sh);
    custom = (Size){(int)video_custom_w, (int)video_custom_h, current, custom_label};

    /* One column at x 220 as in the game while everything fits into five
     * rows, otherwise two. On Android slot 0 reuses the first descriptor
     * of RES_BUTTONS and the 4:3 modes stay hidden. */
#ifdef __ANDROID__
    int total = nsizes > 0 ? nsizes : 1;
    int first_extra = 1;
    int base_slot = 0;
#else
    int total = 3 + nsizes;
    int first_extra = 0;
    int base_slot = 3;
#endif
    int x0 = total <= 5 ? 220 : 110, x1 = 330;
    for (int i = 0; i < 3; i++)
        WW(RES_BUTTONS + DESC_SIZE * i, (uint16_t)x0);
    for (int i = first_extra; i < nsizes; i++) {
        int slot = base_slot + i;
        uint32_t d = descs + DESC_SIZE * i;
        memcpy(MEM + d, MEM + RES_BUTTONS, DESC_SIZE);
        WW(d + 0, (uint16_t)(slot < 5 ? x0 : x1));
        WW(d + 2, (uint16_t)(140 + 30 * (slot % 5)));
        WD(d + 8, TEXT_OURS + i);
        WW(d + 14, (uint16_t)(ITEM_OURS + i));
        WD(d + 16, TEXT_OURS + i);
    }
}

/* An added button stands for item ITEM_CUSTOM with its own size */
static bool event(uint32_t page, uint16_t *item)
{
    int k = *item - ITEM_OURS;
    if (k >= 0 && k < nsizes) {
        video_custom_w = (uint32_t)sizes[k].w;
        video_custom_h = (uint32_t)sizes[k].h;
        custom = (Size){sizes[k].w, sizes[k].h, sizes[k].percent, custom_label};
        if (sizes[k].percent > 0) {
            settings_set("ui_scale", sizes[k].percent);
#ifdef __ANDROID__
            settings_set("dynamic_res", 1);
#endif
        } else {
            settings_set("dynamic_res", 0);
            settings_set("ui_scale", 0);
        }
        save_size();
        *item = ITEM_CUSTOM;
    } else if (*item >= ITEM_CUSTOM - 3 && *item < ITEM_CUSTOM) {
        /* The game's own buttons need S2R_RES.TXT too: without it FN_RES_MAX
         * takes every start for the first and goes back to the screen-wide
         * size. Also turn off dynamic resolution and UI scale override so
         * the classic 4:3 choice sticks on the next launch. */
        settings_set("dynamic_res", 0);
        settings_set("ui_scale", 0);
        save_size();
    }
    return false;
}

static MenuHook hook = {.event = event, .text = text};

void resolution_apply_dynamic(bool on)
{
    if (opt_res)
        return;
    if (on) {
        if (sync_dynamic_size(true))
            WW(RES_CHOICE, 3);
    } else {
        save_size();
    }
}

void resolution_apply_ui_scale(int percent)
{
    if (opt_res)
        return;
    if (percent <= 0 && sync_dynamic_size(true)) {
        WW(RES_CHOICE, 3);
        force_live_resize = true;
        return;
    }
    int sw = 0, sh = 0;
    target_surface(&sw, &sh);
    if (sw <= 0 || sh <= 0)
        return;
    int pct = percent > 0 ? percent : auto_ui_scale(sh);
    int w, h;
    compute_scaled(sw, sh, pct, &w, &h);
    video_custom_w = (uint32_t)w;
    video_custom_h = (uint32_t)h;
    custom = (Size){w, h, pct, custom_label};
    WW(RES_CHOICE, 3);
    save_size();
    force_live_resize = true;
}

static void init(void)
{
    for (int i = 0; i < MAX_SIZES; i++)
        label_addrs[i] = mod_alloc(LABEL_SIZE);
    custom_label = mod_alloc(LABEL_SIZE);
    descs = mod_alloc(DESC_SIZE * MAX_SIZES);

    load_res_dat();
    /* A screen larger than the largest size still counts: a 5K monitor or
     * a scaled Retina display (3420x2214 behind 1710x1107 points) gets its
     * smaller scales, add_size() drops the ones that do not fit. */
    int sw = 0, sh = 0;
    target_surface(&sw, &sh);
    bool screen = sw >= 640 && sh >= 480;
    if (!opt_res) {
        video_custom_w = 1920;
        video_custom_h = 1080;
        if (screen) {
            int w, h;
            compute_scaled(sw, sh, auto_ui_scale(sh), &w, &h);
            video_custom_w = (uint32_t)w;
            video_custom_h = (uint32_t)h;
        }
        load_size();
        video_dynamic_default = resolution_dynamic_default();
        if (!sync_dynamic_size(false)) {
            int ui_scale = opt_ui_scale ? opt_ui_scale : settings_get("ui_scale", 0);
            if (ui_scale > 0 && screen) {
                int w, h;
                compute_scaled(sw, sh, ui_scale, &w, &h);
                video_custom_w = (uint32_t)w;
                video_custom_h = (uint32_t)h;
            }
        }
    }
    if (saved_res_dat < 0) {
        /* When SAVE\RES.DAT does not exist yet, startup skips RET_STARTUP_MAX;
         * select mode 0x107 here when dynamic resolution or an explicit scale
         * override is active. */
        int ui_scale = opt_ui_scale ? opt_ui_scale : settings_get("ui_scale", 0);
        if (opt_res || (is_dynamic() && sw > 0 && sh > 0) || (screen && ui_scale > 0))
            WW(RES_CHOICE, 3);
    }
#ifdef __ANDROID__
    /* Phones always run widescreen mode 0x107 and hide the 4:3 buttons. */
    WW(RES_CHOICE, 3);
    WW(RES_BUTTONS + 14, ITEM_OURS);
    WD(RES_BUTTONS + 8, TEXT_OURS);
    WD(RES_BUTTONS + 16, TEXT_OURS);
#endif

    rebuild_sizes();
    menu_hook(&hook);
    video_set_custom_mode_cb(before_custom_mode);
}

MOD("resolution", init);

/* Creates the added buttons on the menu page, as the game creates its
 * own: allocate 0x23 bytes, construct from the descriptor, add to page. */
static void add_buttons(uint32_t page)
{
    CPU saved = cpu;
#ifdef __ANDROID__
    int first = 1;
#else
    int first = 0;
#endif
    for (int i = first; i < nsizes; i++) {
        EAX = 0x23;
        MOD_CALL(FN_WIDGET_ALLOC);
        if (!EAX)
            break;
        EDX = descs + DESC_SIZE * i;
        MOD_CALL(FN_BUTTON_NEW);
        EDX = EAX;
        EAX = page;
        MOD_CALL(FN_MENU_ADD);
    }
    cpu = saved;
}

/* Highest index the free memory allows, 2 at most */
MOD_REPLACE(FN_RES_MAX)
{
    uint32_t ret = RD(ESP);
    if (ret == RET_MENU_MAX) {
        sync_dynamic_size(false);
        rebuild_sizes();
        add_buttons(ESI);
    }
    MOD_ORIGINAL(FN_RES_MAX);
#ifdef __ANDROID__
    if (ret == RET_MENU_MAX)
        EAX = 0;    /* hide 800x600 and 1024x768; slot 0 holds sizes[0] */
#endif
    if (ret == RET_STARTUP_MAX) {
        /* keep a saved index 3 instead of lowering it; start in mode 0x107
         * when dynamic resolution is active or a UI scale / --res override
         * is set (leaving an upgraded player's saved choice intact when
         * dynamic_res defaulted off). */
        int sw = 0, sh = 0;
        target_surface(&sw, &sh);
        int ui_scale = opt_ui_scale ? opt_ui_scale : settings_get("ui_scale", 0);
        bool screen = sw >= 640 && sh >= 480;
        if (opt_res || (is_dynamic() && sw > 0 && sh > 0) || (screen && ui_scale > 0))
            WW(RES_CHOICE, 3);
#ifdef __ANDROID__
        /* Always use widescreen mode 0x107 on Android, even if an earlier run
         * saved a 4:3 index in RES.DAT. */
        WW(RES_CHOICE, 3);
#endif
        EAX = 3;
    }
}
