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
 * With the screen size known the buttons are the screen at 100% to 300%:
 * the game draws at the smaller size and the window scales it up, so a
 * large screen does not make everything tiny. Otherwise (headless) they
 * are common sizes. A phone counts in lines instead, from the game's 480
 * up, always as wide as the screen. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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
    {1280, 720, 0, 0}, {1366, 768, 0, 0}, {1600, 900, 0, 0},
    {1920, 1080, 0, 0}, {2560, 1440, 0, 0}, {3840, 2160, 0, 0},
};
static const int scales[] = {100, 125, 150, 200, 250, 300};
#ifdef __ANDROID__
static const int phone_lines[] = {480, 540, 600, 720, 900, 1080};
#endif

/* Up to 5 rows in two columns: the game's three buttons and 7 more */
#define MAX_SIZES 7
static Size sizes[MAX_SIZES];
static int nsizes;
static uint32_t descs;          /* guest descriptors of the added buttons */
static Size custom;              /* the size behind the game's index 3 */
static bool size_saved;          /* the player chose one of ours before */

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
    return w >= 640 && h >= 480 && w <= 3840 && h <= 2160;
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

/* The screen at a scale. The width stays a multiple of 8 in case the
 * renderer copies in larger units. */
static void scaled(int percent, int *w, int *h)
{
    *w = desktop_w * 100 / percent & ~7;
    *h = desktop_h * 100 / percent & ~1;
}

static int by_area(const void *a, const void *b)
{
    const Size *x = a, *y = b;
    return x->w * x->h - y->w * y->h;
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
        if (desktop_w >= 640 && desktop_h >= 480) {
            int sw, sh;
            scaled(desktop_h * 100 / (int)h, &sw, &sh);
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

/* An added button stands for item ITEM_CUSTOM with its own size */
static bool event(uint32_t page, uint16_t *item)
{
    int k = *item - ITEM_OURS;
    if (k >= 0 && k < nsizes) {
        video_custom_w = (uint32_t)sizes[k].w;
        video_custom_h = (uint32_t)sizes[k].h;
        custom = (Size){sizes[k].w, sizes[k].h, sizes[k].percent, custom.label};
        save_size();
        *item = ITEM_CUSTOM;
    }
#ifdef __ANDROID__
    /* The game's own buttons need the file too: without it FN_RES_MAX
     * takes every start for the first and goes back to the screen-wide
     * size. */
    else if (*item >= ITEM_CUSTOM - 3 && *item < ITEM_CUSTOM)
        save_size();
#endif
    return false;
}

static MenuHook hook = {.event = event, .text = text};

static void init(void)
{
    /* A screen larger than the largest size still counts: a 5K monitor or
     * a scaled Retina display (3420x2214 behind 1710x1107 points) gets its
     * smaller scales, add_size() drops the ones that do not fit. */
    bool screen = desktop_w >= 640 && desktop_h >= 480;
    if (!opt_res) {
        video_custom_w = 1920;
        video_custom_h = 1080;
        if (screen) {
            /* the whole-number scale that comes closest to 1080 lines */
            int k = desktop_h / 1080 > 1 ? desktop_h / 1080 : 1, w, h;
            int percent = 100 * k;
#ifdef __ANDROID__
            /* A phone: the game's own 480 lines, as wide as the screen, so
             * windows and buttons get the size a finger needs and the map
             * the width of the display. TinyCC gets __ANDROID__ from
             * runtime/module_tcc.c. */
            percent = desktop_h * 100 / 480;
#endif
            scaled(percent, &w, &h);
            if (valid(w, h)) {
                video_custom_w = (uint32_t)w;
                video_custom_h = (uint32_t)h;
            }
        }
        load_size();
    }

#ifdef __ANDROID__
    if (screen) {
        for (unsigned k = 0; k < sizeof phone_lines / sizeof phone_lines[0]; k++) {
            int w, h;
            if (phone_lines[k] > desktop_h)
                break;
            scaled(desktop_h * 100 / phone_lines[k], &w, &h);
            add_size(w, h, 0);
        }
    } else
#else
    if (screen) {
        for (unsigned k = 0; k < sizeof scales / sizeof scales[0]; k++) {
            int w, h;
            scaled(scales[k], &w, &h);
            add_size(w, h, scales[k]);
        }
    } else
#endif
    {
        for (unsigned k = 0; k < sizeof common / sizeof common[0]; k++)
            add_size(common[k].w, common[k].h, 0);
    }
    add_size((int)video_custom_w, (int)video_custom_h, 0);
    qsort(sizes, (size_t)nsizes, sizeof sizes[0], by_area);
    int current = 0;
    for (int i = 0; i < nsizes; i++) {
        sizes[i].label = mod_alloc(LABEL_SIZE);
        if (sizes[i].w == (int)video_custom_w && sizes[i].h == (int)video_custom_h)
            current = sizes[i].percent;
    }
    custom = (Size){(int)video_custom_w, (int)video_custom_h, current, mod_alloc(LABEL_SIZE)};
    menu_hook(&hook);

    /* One column at x 220 as in the game while everything fits into five
     * rows, otherwise two. */
    int total = 3 + nsizes;
    int x0 = total <= 5 ? 220 : 110, x1 = 330;
    for (int i = 0; i < 3; i++)
        WW(RES_BUTTONS + DESC_SIZE * i, (uint16_t)x0);
    descs = mod_alloc(DESC_SIZE * MAX_SIZES);
    for (int i = 0; i < nsizes; i++) {
        int slot = 3 + i;
        uint32_t d = descs + DESC_SIZE * i;
        memcpy(MEM + d, MEM + RES_BUTTONS, DESC_SIZE);
        WW(d + 0, (uint16_t)(slot < 5 ? x0 : x1));
        WW(d + 2, (uint16_t)(140 + 30 * (slot % 5)));
        WD(d + 8, TEXT_OURS + i);
        WW(d + 14, (uint16_t)(ITEM_OURS + i));
        WD(d + 16, TEXT_OURS + i);
    }
}

MOD("resolution", init);

/* Creates the added buttons on the menu page, as the game creates its
 * own: allocate 0x23 bytes, construct from the descriptor, add to page. */
static void add_buttons(uint32_t page)
{
    CPU saved = cpu;
    for (int i = 0; i < nsizes; i++) {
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
    if (ret == RET_MENU_MAX)
        add_buttons(ESI);
    MOD_ORIGINAL(FN_RES_MAX);
    if (ret == RET_STARTUP_MAX) {
        /* keep a saved index 3 instead of lowering it */
        if (opt_res)
            WW(RES_CHOICE, 3);
#ifdef __ANDROID__
        /* a phone starts at the screen-wide size, not the game's 640x480 */
        if (!size_saved)
            WW(RES_CHOICE, 3);
#endif
        EAX = 3;
    }
}
