/* The launcher window's drawing kit; see ui.h.
 *
 * The fonts come with the program (third_party/alegreyasans,
 * unifrakturcook and cinzel, built in by tools/bin2c.c); stb_truetype renders their
 * glyphs into one texture at the screen's pixel size. The faces of the
 * buttons, their stone edges and the dark backdrop are made here from noise
 * in the colours of the game's buttons and at the size of the game's
 * pixels, so they look like its own without taking anything from it. */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "../third_party/stb/stb_truetype.h"
#include "icon.h"
#include "rt.h"
#include "ui.h"

extern const unsigned char font_alegreya_regular[], font_alegreya_bold[], font_unifraktur[], font_cinzel[];

/* Latin-1, and the few characters beyond it that German and English text
 * uses: typographic quotes, the ellipsis, the euro sign, a bullet */
static const int extras[] = {0x2018, 0x2019, 0x201a, 0x201c, 0x201d, 0x201e, 0x2026, 0x20ac, 0x2022};
#define NEXTRA ((int)(sizeof extras / sizeof extras[0]))
#define NGLYPHS (95 + 96 + NEXTRA)

typedef struct {
    const unsigned char *ttf;
    float size;                 /* em size, design pixels */
    stbtt_fontinfo info;
    float k;                    /* font units to screen pixels */
    float ascent, line;         /* screen pixels */
    stbtt_packedchar chars[NGLYPHS];
} Font;

/* Alegreya Sans: a sturdy sans like the game's menu lettering, with the
 * calligraphic strokes of a book face, readable in long German lines.
 * Titles in the blackletter of the logo and of the game's own title. */
static Font fonts[FONT_COUNT] = {
    [FONT_BODY] = {.ttf = font_alegreya_regular, .size = 19},
    [FONT_SMALL] = {.ttf = font_alegreya_regular, .size = 15.5f},
    [FONT_BUTTON] = {.ttf = font_alegreya_bold, .size = 18},
    [FONT_PAGE] = {.ttf = font_unifraktur, .size = 34},
    [FONT_PAGE_NUMERAL] = {.ttf = font_cinzel, .size = 30},
    [FONT_TITLE] = {.ttf = font_unifraktur, .size = 58},
    [FONT_NUMERAL] = {.ttf = font_cinzel, .size = 54},
};

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *atlas, *logo;
static int atlas_size;
static float scale = 1, ox, oy;   /* screen pixels per design pixel, and the margin */
/* the design's size: UI_W x UI_H, or on a phone as wide as the screen */
static float design_w = UI_W, design_h = UI_H;
static bool compact;
static SDL_FRect picture_at = {0, 0, UI_W, UI_H};
static SDL_Cursor *hand_cursor, *arrow_cursor;
static bool hand_shown;

/* the made textures, one texel per game pixel, and the picture behind */
static SDL_Texture *tex_green, *tex_red, *tex_edge, *tex_stone, *tex_panel, *tex_picture;
static int tex_w, tex_h;          /* of the button faces */
static int panel_w, panel_h;      /* of tex_panel */

/* input since the last frame, in design pixels */
static float mouse_x = -1, mouse_y = -1;
static bool held;                 /* left button down */
static float down_x, down_y;      /* where it went down */
static bool released;
/* A widget took this frame's click. A window the click opens (languages,
 * a question) is drawn in the same frame above the page, and its button
 * under the pointer took the same click: it closed before it was seen. */
static bool click_taken;
static float wheel_steps;         /* mouse wheel since the last frame, away from the player > 0 */
static bool drag_claimed;         /* a drag scrolled a list: its release clicks nothing */
/* ui_scroll_begin's area in design pixels: widgets outside take no clicks */
static bool clip_on;
static float clip_x0, clip_y0, clip_x1, clip_y1;
#define IN_CLIP(px, py) (!clip_on || ((px) >= clip_x0 && (px) < clip_x1 && (py) >= clip_y0 && (py) < clip_y1))
static float up_x, up_y;
static SDL_Keycode keys[16];
static int nkeys;
/* Keyboard focus: buttons count in the order they are drawn. The ring is
 * shown once Tab was pressed and hidden again by the mouse. */
static int focus = -1, activated = -1;
static bool show_focus;
static int nbuttons, last_nbuttons;
static bool over_button, blocked, disabled;

/* text quads, sent to the renderer in batches */
#define MAXQUADS 1024
static SDL_Vertex verts[MAXQUADS * 4];
static int indices[MAXQUADS * 6];
static int nquads;

static SDL_FColor fcolor(UiColor c)
{
    return (SDL_FColor){c.r / 255.f, c.g / 255.f, c.b / 255.f, c.a / 255.f};
}

static UiColor mix(UiColor a, UiColor b, float t)
{
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return (UiColor){(uint8_t)(a.r + (b.r - a.r) * t), (uint8_t)(a.g + (b.g - a.g) * t),
                     (uint8_t)(a.b + (b.b - a.b) * t), (uint8_t)(a.a + (b.a - a.a) * t)};
}

static void flush(void)
{
    if (nquads)
        SDL_RenderGeometry(renderer, atlas, verts, nquads * 4, indices, nquads * 6);
    nquads = 0;
}

/* ---- textures ---- */

static float lattice(int x, int y, int seed)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return (float)((h ^ (h >> 16)) & 0xffffff) / 16777215.f;
}

static float smooth_noise(float x, float y, int seed)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = lattice(xi, yi, seed), b = lattice(xi + 1, yi, seed);
    float c = lattice(xi, yi + 1, seed), d = lattice(xi + 1, yi + 1, seed);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

static float fbm(float x, float y, int seed)
{
    float v = 0, amp = 0.5f;
    for (int o = 0; o < 4; o++) {
        v += amp * smooth_noise(x, y, seed + o);
        x *= 2;
        y *= 2;
        amp *= 0.5f;
    }
    return v;
}

static int by_value(const void *a, const void *b)
{
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

/* A colour and the share of the area that has it or one listed before */
typedef struct {
    UiColor c;
    float upto;
} Shade;

static void pixel_scaling(SDL_Texture *t)
{
    /* SDL 3.4 keeps pixels even at factors like 1.25; older ones get nearest */
    if (!SDL_SetTextureScaleMode(t, SDL_SCALEMODE_PIXELART))
        SDL_SetTextureScaleMode(t, SDL_SCALEMODE_NEAREST);
}

/* Blotches of a few colours in given shares, as the game's buttons have:
 * the shares are taken from the noise's own distribution, so they hold. */
static SDL_Texture *mottled(int w, int h, float grain, const Shade *shades, int n, int seed)
{
    size_t count = (size_t)w * h;
    float *v = malloc(count * sizeof *v), *sorted = malloc(count * sizeof *v);
    uint8_t *rgba = malloc(count * 4);
    SDL_Texture *t = NULL;
    if (!v || !sorted || !rgba)
        goto out;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            v[(size_t)y * w + x] = fbm(x / grain, y / grain, seed);
    memcpy(sorted, v, count * sizeof *v);
    qsort(sorted, count, sizeof *v, by_value);
    float limit[8];
    for (int i = 0; i < n; i++)
        limit[i] = sorted[(size_t)fminf(shades[i].upto * (count - 1), (float)(count - 1))];
    for (size_t i = 0; i < count; i++) {
        int k = 0;
        while (k < n - 1 && v[i] > limit[k])
            k++;
        UiColor c = shades[k].c;
        rgba[4 * i] = c.r;
        rgba[4 * i + 1] = c.g;
        rgba[4 * i + 2] = c.b;
        rgba[4 * i + 3] = 0xff;
    }
    t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    if (t) {
        SDL_UpdateTexture(t, NULL, rgba, w * 4);
        pixel_scaling(t);
    }
out:
    free(v);
    free(sorted);
    free(rgba);
    return t;
}

static void make_textures(void)
{
    /* the shares counted on the game's main menu buttons */
    static const Shade green[] = {
        {{0x00, 0x18, 0x20, 0xff}, 0.70f}, {{0x04, 0x2c, 0x20, 0xff}, 0.83f},
        {{0x0c, 0x38, 0x18, 0xff}, 0.87f}, {{0x20, 0x45, 0x18, 0xff}, 0.97f},
        {{0x45, 0x51, 0x2c, 0xff}, 1.0f},
    };
    static const Shade red[] = {
        {{0x59, 0x0c, 0x04, 0xff}, 0.68f}, {{0x6d, 0x18, 0x0c, 0xff}, 0.89f},
        {{0x82, 0x24, 0x1c, 0xff}, 0.94f}, {{0x96, 0x38, 0x2c, 0xff}, 0.99f},
        {{0xaa, 0x4d, 0x41, 0xff}, 1.0f},
    };
    static const Shade edge[] = {
        {{0x8e, 0x92, 0x75, 0xff}, 0.25f}, {{0xae, 0xae, 0x96, 0xff}, 0.70f},
        {{0xc3, 0xc7, 0xb2, 0xff}, 1.0f},
    };
    /* the main menu's grey sky, dark enough for light text */
    static const Shade stone[] = {
        {{0x1a, 0x1b, 0x21, 0xff}, 0.55f}, {{0x20, 0x22, 0x29, 0xff}, 0.82f},
        {{0x27, 0x29, 0x31, 0xff}, 0.96f}, {{0x31, 0x34, 0x3d, 0xff}, 1.0f},
    };
    /* the in-game windows' mottled green marble (patter01's three shades) */
    static const Shade panel[] = {
        {{0x07, 0x2f, 0x23, 0xff}, 0.37f}, {{0x0f, 0x3b, 0x1b, 0xff}, 0.86f},
        {{0x23, 0x47, 0x1b, 0xff}, 1.0f},
    };
    tex_w = 512;
    tex_h = 96;
    tex_green = mottled(tex_w, tex_h, 3.5f, green, 5, 11);
    tex_red = mottled(tex_w, tex_h, 3.5f, red, 5, 23);
    tex_edge = mottled(tex_w, 32, 1.5f, edge, 3, 37);
    tex_stone = mottled(640, 480, 9.0f, stone, 4, 41);
    panel_w = 256;
    panel_h = 256;
    tex_panel = mottled(panel_w, panel_h, 2.5f, panel, 3, 53);
}

/* Packs every font at the current scale, trying larger textures until
 * all glyphs fit. */
static bool pack_fonts(void)
{
    for (int size = 512; size <= 4096; size *= 2) {
        unsigned char *alpha = calloc((size_t)size, (size_t)size);
        stbtt_pack_context pc;
        if (!alpha || !stbtt_PackBegin(&pc, alpha, size, size, 0, 1, NULL)) {
            free(alpha);
            return false;
        }
        bool fits = true;
        for (int f = 0; f < FONT_COUNT && fits; f++) {
            Font *ft = &fonts[f];
            float px = ft->size * scale;
            stbtt_InitFont(&ft->info, ft->ttf, stbtt_GetFontOffsetForIndex(ft->ttf, 0));
            ft->k = stbtt_ScaleForMappingEmToPixels(&ft->info, px);
            int asc, desc, gap;
            stbtt_GetFontVMetrics(&ft->info, &asc, &desc, &gap);
            ft->ascent = asc * ft->k;
            ft->line = (asc - desc + gap) * ft->k;
            /* small text gets horizontal oversampling, which places
             * glyphs at fractions of a pixel */
            stbtt_PackSetOversampling(&pc, px < 40 ? 2 : 1, 1);
            stbtt_pack_range ranges[3] = {
                {.font_size = STBTT_POINT_SIZE(px), .first_unicode_codepoint_in_range = 32,
                 .num_chars = 95, .chardata_for_range = ft->chars},
                {.font_size = STBTT_POINT_SIZE(px), .first_unicode_codepoint_in_range = 160,
                 .num_chars = 96, .chardata_for_range = ft->chars + 95},
                {.font_size = STBTT_POINT_SIZE(px), .array_of_unicode_codepoints = (int *)extras,
                 .num_chars = NEXTRA, .chardata_for_range = ft->chars + 191},
            };
            fits = stbtt_PackFontRanges(&pc, ft->ttf, 0, ranges, 3);
        }
        stbtt_PackEnd(&pc);
        if (!fits) {
            free(alpha);
            continue;
        }
        uint8_t *rgba = malloc((size_t)size * size * 4);
        if (!rgba) {
            free(alpha);
            return false;
        }
        for (size_t i = 0; i < (size_t)size * size; i++) {
            rgba[4 * i] = rgba[4 * i + 1] = rgba[4 * i + 2] = 255;
            rgba[4 * i + 3] = alpha[i];
        }
        free(alpha);
        if (atlas)
            SDL_DestroyTexture(atlas);
        atlas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, size, size);
        if (atlas) {
            SDL_UpdateTexture(atlas, NULL, rgba, size * 4);
            SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND);
            SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_LINEAR);
        }
        free(rgba);
        atlas_size = size;
        return atlas != NULL;
    }
    return false;
}

/* Screen pixels per design pixel, at most: from 4.09 on the fonts no longer
 * fit the largest texture pack_fonts() tries, as on a large tablet */
#define MAX_SCALE 4.f

/* The scale follows the window's size in pixels: the design fits in, in
 * the middle, should a window manager have made the window another shape.
 * A phone's screen is twice as wide as high and small: the design gets
 * its whole width and fewer pixels in height, so everything is larger. */
static void rescale(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    if (pw <= 0 || ph <= 0)
        return;
    float s;
    if (compact) {
        s = SDL_min((float)ph / UI_COMPACT_H, (float)pw / UI_COMPACT_W);
        s = SDL_min(s, MAX_SCALE);
        design_w = floorf(pw / s);
        design_h = roundf(ph / s);
        ox = oy = 0;
    } else {
        s = SDL_min((float)pw / UI_W, (float)ph / UI_H);
        s = SDL_min(s, MAX_SCALE);
        ox = floorf((pw - UI_W * s) / 2);
        oy = floorf((ph - UI_H * s) / 2);
    }
    if (s == scale && atlas)
        return;
    scale = s;
    if (!pack_fonts())
        fatal("cannot prepare the launcher's fonts");
}

bool ui_open(const char *title)
{
    SDL_SetHint(SDL_HINT_APP_NAME, "ReSettlered II");
    /* the name of the desktop file (packaging/linux), so desktops find
     * the icon and group the windows */
    SDL_SetHint(SDL_HINT_APP_ID, "resettlered2");
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS)) {
        WARN("SDL_Init: %s", SDL_GetError());
        return false;
    }
    /* The size in the system's units: on Windows and X11 those are
     * pixels, so the design grows with the display's scale setting; on
     * macOS and Wayland the pixel density does it. */
    float cs = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
    if (cs <= 0)
        cs = 1;
    SDL_WindowFlags flags = SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN;
#ifdef __ANDROID__
    android_window_flags(&flags);
#endif
    int ww = (int)(UI_W * cs), wh = (int)(UI_H * cs), pw, ph;
    const char *phone = SDL_getenv("S2R_PHONE");
    if (phone && SDL_sscanf(phone, "%dx%d", &pw, &ph) == 2 && pw > 0 && ph > 0) {
        ww = pw;
        wh = ph;
        flags &= ~SDL_WINDOW_HIGH_PIXEL_DENSITY;
    }
    window = SDL_CreateWindow(title, ww, wh, flags);
    if (!window) {
        WARN("SDL_CreateWindow: %s", SDL_GetError());
        return false;
    }
    platform_set_icon(window);
    /* On Windows the launcher draws in software. G-Sync's windowed mode
     * takes any window with a Direct3D swap chain as a game and runs the
     * whole screen at its frame rate: two frames a second when idle made
     * it flicker, an even sixty took a 240 Hz desktop and its mouse pointer
     * down to sixty. A window drawn in software is composed by Windows like
     * any other, and a frame of the launcher takes about 2 ms on the CPU. */
    const char *driver = NULL;
#ifdef _WIN32
    if (!SDL_GetHint(SDL_HINT_RENDER_DRIVER))
        driver = SDL_SOFTWARE_RENDERER;
#endif
    SDL_Renderer *r = SDL_CreateRenderer(window, driver);
    if (!r) {
        WARN("SDL_CreateRenderer: %s", SDL_GetError());
        return false;
    }
    SDL_SetRenderVSync(r, 1);
    ui_attach(window, r);
    SDL_ShowWindow(window);
    return true;
}

void ui_attach(SDL_Window *w, SDL_Renderer *r)
{
    window = w;
    renderer = r;
#ifdef __ANDROID__
    compact = true;
#endif
    /* S2R_PHONE=WxH lays a computer's window out as a phone of that size, to
     * check the phone's pages without one */
    if (SDL_getenv("S2R_PHONE"))
        compact = true;
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    for (int q = 0; q < MAXQUADS; q++) {
        static const int corner[6] = {0, 1, 2, 1, 3, 2};
        for (int i = 0; i < 6; i++)
            indices[q * 6 + i] = q * 4 + corner[i];
    }
    const IconImage *im = &icon_images[0];
    logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, im->w, im->h);
    if (logo) {
        SDL_UpdateTexture(logo, NULL, im->rgba, im->w * 4);
        SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(logo, SDL_SCALEMODE_LINEAR);
    }
    make_textures();
    hand_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    arrow_cursor = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
    rescale();
}

void ui_close(void)
{
    if (renderer)
        SDL_DestroyRenderer(renderer);
    if (window)
        SDL_DestroyWindow(window);
    renderer = NULL;
    window = NULL;
    atlas = logo = tex_green = tex_red = tex_edge = tex_stone = tex_panel = tex_picture = NULL;
}

SDL_Window *ui_window(void)
{
    return window;
}

bool ui_attached(void)
{
    return renderer != NULL;
}

void ui_reset_input(void)
{
    mouse_x = mouse_y = -1;
    held = false;
    released = false;
    click_taken = false;
    wheel_steps = 0;
    drag_claimed = false;
    nkeys = 0;
    focus = -1;
    activated = -1;
    show_focus = false;
    over_button = false;
    if (hand_shown && arrow_cursor) {
        SDL_SetCursor(arrow_cursor);
        hand_shown = false;
    }
}

bool ui_clicked_outside(float x, float y, float w, float h)
{
    if (blocked || !released || click_taken || drag_claimed)
        return false;
    bool in_down = down_x >= x && down_x < x + w && down_y >= y && down_y < y + h;
    bool in_up = up_x >= x && up_x < x + w && up_y >= y && up_y < y + h;
    if (in_down || in_up)
        return false;
    click_taken = true;
    return true;
}

bool ui_compact(void)
{
    return compact;
}

float ui_width(void)
{
    return design_w;
}

float ui_height(void)
{
    return design_h;
}

void ui_backdrop_at(float x, float y, float w, float h)
{
    picture_at = (SDL_FRect){x, y, w, h};
}

void ui_backdrop(const uint32_t *argb, int w, int h)
{
    if (tex_picture)
        SDL_DestroyTexture(tex_picture);
    tex_picture = NULL;
    if (!argb || !renderer)
        return;
    tex_picture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (tex_picture) {
        SDL_UpdateTexture(tex_picture, NULL, argb, w * 4);
        /* the game's pictures are pixel art */
        if (!SDL_SetTextureScaleMode(tex_picture, SDL_SCALEMODE_PIXELART))
            SDL_SetTextureScaleMode(tex_picture, SDL_SCALEMODE_LINEAR);
    }
}

void ui_panel_tile(const uint32_t *argb, int w, int h)
{
    if (!argb || w <= 0 || h <= 0 || !renderer)
        return;
    SDL_Texture *t = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t)
        return;
    SDL_UpdateTexture(t, NULL, argb, w * 4);
    pixel_scaling(t);
    if (tex_panel)
        SDL_DestroyTexture(tex_panel);
    tex_panel = t;
    panel_w = w;
    panel_h = h;
}

/* ---- input ---- */

static void to_design(float wx, float wy, float *x, float *y)
{
    float d = SDL_GetWindowPixelDensity(window);
    *x = (wx * d - ox) / scale;
    *y = (wy * d - oy) / scale;
}

void ui_event(const SDL_Event *e)
{
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION:
        to_design(e->motion.x, e->motion.y, &mouse_x, &mouse_y);
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (e->button.button == SDL_BUTTON_LEFT) {
            to_design(e->button.x, e->button.y, &down_x, &down_y);
            mouse_x = down_x;
            mouse_y = down_y;
            held = true;
            show_focus = false;
        }
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        if (e->button.button == SDL_BUTTON_LEFT && held) {
            to_design(e->button.x, e->button.y, &up_x, &up_y);
            held = false;
            released = true;
        }
        break;
    case SDL_EVENT_MOUSE_WHEEL:
        wheel_steps += e->wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e->wheel.y : e->wheel.y;
        break;
    case SDL_EVENT_WINDOW_MOUSE_LEAVE:
        mouse_x = mouse_y = -1;
        break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
        rescale();
        break;
    case SDL_EVENT_KEY_DOWN: {
        SDL_Keycode k = e->key.key;
        if (k == SDLK_AC_BACK)
            k = SDLK_ESCAPE;        /* Android's back button */
        if (k == SDLK_TAB && last_nbuttons > 0) {
            bool back = e->key.mod & SDL_KMOD_SHIFT;
            if (!show_focus && focus >= 0)
                ;                           /* show where it is first */
            else if (focus < 0)
                focus = back ? last_nbuttons - 1 : 0;
            else
                focus = (focus + (back ? last_nbuttons - 1 : 1)) % last_nbuttons;
            show_focus = true;
        } else if ((k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) && show_focus && focus >= 0) {
            activated = focus;
        } else if (nkeys < (int)(sizeof keys / sizeof keys[0])) {
            keys[nkeys++] = k;
        }
        break;
    }
    }
}

void ui_click(float x, float y)
{
    mouse_x = down_x = up_x = x;
    mouse_y = down_y = up_y = y;
    released = true;
}

void ui_wheel(float x, float y, float steps)
{
    mouse_x = x;
    mouse_y = y;
    wheel_steps += steps;
}

void ui_press(SDL_Keycode k)
{
    SDL_Event e = {.type = SDL_EVENT_KEY_DOWN};
    e.key.key = k;
    ui_event(&e);
}

static char shot_path[1100];

void ui_shot(const char *path)
{
    snprintf(shot_path, sizeof shot_path, "%s", path);
}

bool png_write(const char *path, const uint32_t *argb, int w, int h);

static void save_shot(void)
{
    SDL_Surface *s = SDL_RenderReadPixels(renderer, NULL);
    SDL_Surface *c = s ? SDL_ConvertSurface(s, SDL_PIXELFORMAT_ARGB8888) : NULL;
    if (c && c->pitch == c->w * 4 && png_write(shot_path, c->pixels, c->w, c->h))
        INFO("screenshot %s", shot_path);
    else
        WARN("cannot save the screenshot %s: %s", shot_path, SDL_GetError());
    SDL_DestroySurface(c);
    SDL_DestroySurface(s);
    shot_path[0] = 0;
}

bool ui_key(SDL_Keycode k)
{
    if (blocked)
        return false;
    for (int i = 0; i < nkeys; i++)
        if (keys[i] == k)
            return true;
    return false;
}

void ui_block(bool on)
{
    blocked = on;
}

void ui_drop_keys(void)
{
    nkeys = 0;
}

void ui_disabled(bool on)
{
    disabled = on;
}

/* ---- shapes ---- */

/* design rectangle to screen pixels, with edges on whole pixels */
static SDL_FRect rect(float x, float y, float w, float h)
{
    float x0 = roundf(ox + x * scale), y0 = roundf(oy + y * scale);
    float x1 = roundf(ox + (x + w) * scale), y1 = roundf(oy + (y + h) * scale);
    return (SDL_FRect){x0, y0, x1 - x0, y1 - y0};
}

static SDL_FRect inset(SDL_FRect r, float d)
{
    return (SDL_FRect){r.x + d, r.y + d, r.w - 2 * d, r.h - 2 * d};
}

/* one pixel of the game, in screen pixels */
static float gpx(void)
{
    return SDL_max(1.f, roundf(UI_GAME * scale));
}

static void fill(SDL_FRect r, UiColor c)
{
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
    SDL_RenderFillRect(renderer, &r);
}

static void gradient(SDL_FRect r, UiColor top, UiColor bottom)
{
    SDL_FColor t = fcolor(top), b = fcolor(bottom);
    SDL_Vertex v[4] = {
        {{r.x, r.y}, t, {0, 0}}, {{r.x + r.w, r.y}, t, {0, 0}},
        {{r.x, r.y + r.h}, b, {0, 0}}, {{r.x + r.w, r.y + r.h}, b, {0, 0}},
    };
    SDL_RenderGeometry(renderer, NULL, v, 4, indices, 6);
}

/* r filled with a made texture, a texel per game pixel, from texel sx, sy */
static void textured(SDL_Texture *t, SDL_FRect r, float sx, float sy, float tw, float th)
{
    if (!t || r.w <= 0 || r.h <= 0) {
        fill(r, (UiColor){0x10, 0x12, 0x16, 0xff});
        return;
    }
    float px = UI_GAME * scale;
    /* where r is exactly as wide or high as the texture, there is no room
     * to move the start, and fmodf(x, 0) is NaN: SDL got a NaN rectangle
     * and drew nothing */
    float rx = tw - r.w / px, ry = th - r.h / px;
    SDL_FRect src = {rx != 0 ? fmodf(sx, rx) : 0, ry != 0 ? fmodf(sy, ry) : 0, r.w / px, r.h / px};
    if (src.x < 0)
        src.x = 0;
    if (src.y < 0)
        src.y = 0;
    SDL_RenderTexture(renderer, t, &src, &r);
}

/* The game's edge: light stone at the top and left, black at the bottom
 * and right; pressed, the other way round. t screen pixels wide. */
static void edges(SDL_FRect r, float t, bool sunken, float seed)
{
    SDL_FRect top = {r.x, r.y, r.w, t}, left = {r.x, r.y, t, r.h};
    SDL_FRect bottom = {r.x, r.y + r.h - t, r.w, t}, right = {r.x + r.w - t, r.y, t, r.h};
    UiColor black = {0, 0, 0, 0xff};
    if (sunken) {
        fill(top, black);
        fill(left, black);
        textured(tex_edge, bottom, seed, 3, 512, 32);
        textured(tex_edge, right, seed + 7, 11, 512, 32);
    } else {
        textured(tex_edge, top, seed, 3, 512, 32);
        textured(tex_edge, left, seed + 7, 11, 512, 32);
        fill(bottom, black);
        fill(right, black);
    }
}

void ui_dim(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    flush();
    fill((SDL_FRect){0, 0, (float)pw, (float)ph}, (UiColor){0, 0, 0, 0x9a});
}

/* ---- text ---- */

static int utf8_next(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    int c = s[0];
    int n = c < 0x80 ? 0 : c < 0xe0 ? 1 : c < 0xf0 ? 2 : 3;
    if (n)
        c &= 0x3f >> n;
    for (int i = 1; i <= n; i++) {
        if ((s[i] & 0xc0) != 0x80) {
            *p = (const char *)s + i;
            return 0xfffd;
        }
        c = c << 6 | (s[i] & 0x3f);
    }
    *p = (const char *)s + 1 + n;
    return c;
}

static int glyph(int cp)
{
    if (cp >= 32 && cp < 127)
        return cp - 32;
    if (cp >= 160 && cp < 256)
        return 95 + cp - 160;
    for (int i = 0; i < NEXTRA; i++)
        if (extras[i] == cp)
            return 191 + i;
    return '?' - 32;
}

/* One line of text from x (screen pixels) on the baseline base, coloured
 * from c0 at g0 to c1 at g0 + gh. Returns the width in screen pixels;
 * draws nothing when draw is false. */
static float run(Font *ft, float x, float base, UiColor c0, UiColor c1, float g0, float gh,
                 const char *s, bool draw)
{
    float xpos = x, ypos = base;
    int prev = 0;
    while (*s) {
        int cp = utf8_next(&s);
        if (cp == '\n')
            break;
        int g = glyph(cp);
        if (g == '?' - 32)
            cp = '?';
        if (prev)
            xpos += stbtt_GetCodepointKernAdvance(&ft->info, prev, cp) * ft->k;
        prev = cp;
        stbtt_aligned_quad q;
        stbtt_GetPackedQuad(ft->chars, atlas_size, atlas_size, g, &xpos, &ypos, &q, 0);
        if (!draw || q.x1 <= q.x0)
            continue;
        if (nquads == MAXQUADS)
            flush();
        SDL_FColor top = fcolor(mix(c0, c1, (q.y0 - g0) / gh));
        SDL_FColor bottom = fcolor(mix(c0, c1, (q.y1 - g0) / gh));
        SDL_Vertex *v = &verts[nquads++ * 4];
        v[0] = (SDL_Vertex){{q.x0, q.y0}, top, {q.s0, q.t0}};
        v[1] = (SDL_Vertex){{q.x1, q.y0}, top, {q.s1, q.t0}};
        v[2] = (SDL_Vertex){{q.x0, q.y1}, bottom, {q.s0, q.t1}};
        v[3] = (SDL_Vertex){{q.x1, q.y1}, bottom, {q.s1, q.t1}};
    }
    if (draw)
        flush();
    return xpos - x;
}

/* a dark copy under the text, one screen pixel or more to the lower right */
static void shadowed(Font *ft, float x, float base, UiColor c0, UiColor c1, float g0, float gh,
                     const char *s)
{
    float d = SDL_max(1.f, roundf(scale));
    UiColor dark = {0, 0, 0, 0xd0};
    run(ft, x + d, base + d, dark, dark, 0, 1, s, true);
    run(ft, x, base, c0, c1, g0, gh, s, true);
}

float ui_text(UiFont f, float x, float y, UiColor c, const char *s)
{
    Font *ft = &fonts[f];
    float base = roundf(oy + y * scale + ft->ascent);
    shadowed(ft, ox + x * scale, base, c, c, 0, 1, s);
    return run(ft, 0, 0, c, c, 0, 1, s, false) / scale;
}

/* the gradient over the letters' height, as the game shades them */
static void gold_run(Font *ft, float x, float base, const char *s, bool shadow)
{
    float cap = ft->size * scale;
    if (shadow)
        shadowed(ft, x, base, UI_YELLOW, UI_GOLD, base - cap * 0.7f, cap * 0.75f, s);
    else
        run(ft, x, base, UI_YELLOW, UI_GOLD, base - cap * 0.7f, cap * 0.75f, s, true);
}

float ui_gold(UiFont f, float x, float y, const char *s)
{
    Font *ft = &fonts[f];
    float base = roundf(oy + y * scale + ft->ascent);
    gold_run(ft, ox + x * scale, base, s, true);
    return run(ft, 0, 0, UI_GOLD, UI_GOLD, 0, 1, s, false) / scale;
}

float ui_text_width(UiFont f, const char *s)
{
    return run(&fonts[f], 0, 0, UI_TEXT, UI_TEXT, 0, 1, s, false) / scale;
}

float ui_line_height(UiFont f)
{
    return fonts[f].line / scale;
}

/* the split of ui_title: the words in FONT_TITLE, a closing Roman numeral
 * in FONT_NUMERAL; returns where the numeral starts in s, or NULL */
static const char *title_numeral(const char *s, char *head, size_t size)
{
    const char *num = strrchr(s, ' ');
    if (num && num[1] && strspn(num + 1, "IVX") == strlen(num + 1))
        num++;
    else
        num = NULL;
    snprintf(head, size, "%.*s", num ? (int)(num - s) : (int)strlen(s), s);
    return num;
}

float ui_title_width(const char *s)
{
    char head[96];
    const char *num = title_numeral(s, head, sizeof head);
    float w = run(&fonts[FONT_TITLE], 0, 0, UI_GOLD, UI_GOLD, 0, 1, head, false);
    if (num)
        w += run(&fonts[FONT_NUMERAL], 0, 0, UI_GOLD, UI_GOLD, 0, 1, num, false);
    return w / scale;
}

void ui_title(float x, float y, const char *s)
{
    /* A Roman numeral at the end goes in FONT_NUMERAL, Roman capitals as in
     * the logo: UnifrakturCook's I reads as J */
    char head[96];
    const char *num = title_numeral(s, head, sizeof head);
    Font *ft = &fonts[FONT_TITLE], *fn = &fonts[FONT_NUMERAL];
    float top = roundf(oy + y * scale), base = roundf(top + ft->ascent);
    float sh = SDL_max(1.f, roundf(2 * scale)), x0 = ox + x * scale;
    UiColor shadow = {0x34, 0x18, 0x04, 0xff};
    /* the logo's light gold at the top of the letters, its orange below */
    UiColor light = {0xff, 0xe7, 0x72, 0xff}, deep = {0xd8, 0x7a, 0x10, 0xff};
    float g0 = base - ft->ascent * 0.62f, gh = ft->ascent * 0.68f;
    run(ft, x0 + sh, base + sh, shadow, shadow, 0, 1, head, true);
    run(ft, x0, base, light, deep, g0, gh, head, true);
    if (num) {
        float x1 = x0 + run(ft, 0, 0, light, light, 0, 1, head, false);
        run(fn, x1 + sh, base + sh, shadow, shadow, 0, 1, num, true);
        run(fn, x1, base, light, deep, g0, gh, num, true);
    }
}

/* Breaks s into lines of at most w design pixels and draws them, or only
 * counts them. Words longer than a line (paths) break anywhere. */
static float paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s, bool draw)
{
    float lh = ui_line_height(f), cy = y;
    char line[1024] = "";
    size_t len = 0;
    for (;;) {
        size_t n = strcspn(s, " \n");
        char cand[1024];
        snprintf(cand, sizeof cand, "%s%s%.*s", line, len ? " " : "", (int)n, s);
        if (!len || ui_text_width(f, cand) <= w) {
            snprintf(line, sizeof line, "%s", cand);
        } else {
            if (draw)
                ui_text(f, x, cy, c, line);
            cy += lh;
            snprintf(line, sizeof line, "%.*s", (int)n, s);
        }
        len = strlen(line);
        /* a word wider than the line: as much as fits, then the rest */
        while (ui_text_width(f, line) > w && len > 1) {
            size_t cut = len;
            char head[1024];
            do {
                do
                    cut--;
                while (cut > 1 && (line[cut] & 0xc0) == 0x80);
                snprintf(head, sizeof head, "%.*s", (int)cut, line);
            } while (cut > 1 && ui_text_width(f, head) > w);
            if (draw)
                ui_text(f, x, cy, c, head);
            cy += lh;
            memmove(line, line + cut, len - cut + 1);
            len = strlen(line);
        }
        s += n;
        if (*s == '\n' || !*s) {
            if (draw && len)
                ui_text(f, x, cy, c, line);
            cy += lh;
            line[0] = 0;
            len = 0;
            if (!*s)
                break;
        }
        s++;
    }
    return cy - y;
}

float ui_paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s)
{
    return paragraph(f, x, y, w, c, s, true);
}

float ui_paragraph_height(UiFont f, float w, const char *s)
{
    return paragraph(f, 0, 0, w, UI_TEXT, s, false);
}

/* ---- widgets ---- */

void ui_logo(float x, float y, float size)
{
    if (!logo)
        return;
    SDL_FRect r = rect(x, y, size, size);
    SDL_RenderTexture(renderer, logo, NULL, &r);
}

static void tile_rect(SDL_Texture *t, int tw, int th, SDL_FRect r)
{
    if (!t || tw <= 0 || th <= 0 || r.w <= 0 || r.h <= 0) {
        fill(r, (UiColor){0x0f, 0x3b, 0x1b, 0xff});
        return;
    }
    float p = gpx();
    float tile_w = tw * p, tile_h = th * p;
    SDL_Rect clip = {(int)r.x, (int)r.y, (int)r.w, (int)r.h};
    SDL_SetRenderClipRect(renderer, &clip);
    for (float y = r.y; y < r.y + r.h; y += tile_h) {
        for (float x = r.x; x < r.x + r.w; x += tile_w) {
            SDL_FRect dst = {x, y, tile_w, tile_h};
            SDL_RenderTexture(renderer, t, NULL, &dst);
        }
    }
    SDL_SetRenderClipRect(renderer, NULL);
}

static float frame_draw(float x, float y, float w, float h, const char *title, bool textured_bg)
{
    SDL_FRect r = rect(x, y, w, h);
    float p = gpx();
    fill(r, (UiColor){0, 0, 0, 0xff});
    SDL_FRect in = inset(r, p);
    edges(in, 3 * p, false, x + y);
    SDL_FRect inside = inset(in, 3 * p);
    if (textured_bg)
        tile_rect(tex_panel, panel_w, panel_h, inside);
    else
        fill(inside, (UiColor){0x0e, 0x10, 0x14, 0xf0});
    float top = y + 4 * UI_GAME;
    if (!title || !title[0])
        return top + 14;
    char head[96];
    const char *num = title_numeral(title, head, sizeof head);
    Font *ft = &fonts[FONT_PAGE], *fn = &fonts[FONT_PAGE_NUMERAL];
    float hw = run(ft, 0, 0, UI_GOLD, UI_GOLD, 0, 1, head, false);
    float nw = num ? run(fn, 0, 0, UI_GOLD, UI_GOLD, 0, 1, num, false) : 0;
    float tw = (hw + nw) / scale;
    float tx = x + (w - tw) / 2;
    ui_gold(FONT_PAGE, tx, top + 4, head);
    if (num) {
        float base = roundf(oy + (top + 4) * scale + ft->ascent);
        gold_run(fn, ox + tx * scale + hw, base, num, true);
    }
    /* the title bar ends in a groove */
    float gy = top + ui_line_height(FONT_PAGE) + 8;
    SDL_FRect groove = rect(x + 4 * UI_GAME + 10, gy, w - 8 * UI_GAME - 20, 0);
    groove.h = p;
    fill(groove, (UiColor){0, 0, 0, 0xff});
    groove.y += p;
    fill(groove, textured_bg ? (UiColor){0x72, 0x7b, 0x62, 0xff} : (UiColor){0x5d, 0x61, 0x6d, 0xff});
    return gy + 16;
}

float ui_frame(float x, float y, float w, float h, const char *title)
{
    return frame_draw(x, y, w, h, title, false);
}

float ui_frame_textured(float x, float y, float w, float h, const char *title)
{
    return frame_draw(x, y, w, h, title, true);
}

/* What the pointer and the keys did to a control in [x0, x1) x [y0, y1):
 * its focus number (-1 when blocked or disabled), the pointer over it,
 * held down on it, and a click or Enter that activates it, which no other
 * control then gets. */
typedef struct {
    int id;
    bool hover, pressed, hit;
} Control;

static Control control(float x0, float y0, float x1, float y1)
{
#define IN(px, py) ((px) >= x0 && (px) < x1 && (py) >= y0 && (py) < y1)
    bool dead = blocked || disabled;
    Control c = {dead ? -1 : nbuttons++, false, false, false};
    c.hover = !dead && IN(mouse_x, mouse_y) && IN_CLIP(mouse_x, mouse_y);
    c.pressed = c.hover && held && IN(down_x, down_y) && !drag_claimed;
    c.hit = !dead && ((released && !click_taken && !drag_claimed && IN(down_x, down_y) && IN(up_x, up_y) &&
                       IN_CLIP(up_x, up_y)) ||
                      activated == c.id);
#undef IN
    if (c.hit)
        click_taken = true;
    if (c.hover)
        over_button = true;
    return c;
}

/* the gold frame around the control the keys reach */
static void focus_ring(SDL_FRect r, float p)
{
    SDL_FRect ring = inset(r, -2 * p);
    UiColor gold = UI_GOLD;
    fill((SDL_FRect){ring.x, ring.y, ring.w, p}, gold);
    fill((SDL_FRect){ring.x, ring.y + ring.h - p, ring.w, p}, gold);
    fill((SDL_FRect){ring.x, ring.y, p, ring.h}, gold);
    fill((SDL_FRect){ring.x + ring.w - p, ring.y, p, ring.h}, gold);
}

bool ui_button(float x, float y, float w, float h, const char *label, UiButtonStyle style)
{
    Control c = control(x, y, x + w, y + h);
    bool hover = c.hover, pressed = c.pressed;

    /* the game's button: a grey line, a light stone and a black edge, a
     * mottled face, letters from yellow to orange; pressed, the edges swap */
    SDL_FRect r = rect(x, y, w, h);
    float p = gpx();
    fill(r, (UiColor){0x5d, 0x61, 0x6d, 0xff});
    SDL_FRect in = inset(r, p);
    edges(in, 2 * p, pressed, x * 3 + y);
    SDL_FRect face = inset(in, 2 * p);
    /* disabled, as the game's grey buttons with grey letters */
    if (disabled)
        fill(face, (UiColor){0x4a, 0x4d, 0x56, 0xff});
    else
        textured(style == BUTTON_RED ? tex_red : tex_green, face, x * 7 + y * 3, y * 2, (float)tex_w, (float)tex_h);
    if (hover)
        fill(face, (UiColor){0xff, 0xf0, 0xb0, 0x16});

    Font *ft = &fonts[FONT_BUTTON];
    float tw = run(ft, 0, 0, UI_GOLD, UI_GOLD, 0, 1, label, false);
    float push = pressed ? p : 0;
    float tx = roundf(r.x + (r.w - tw) / 2 + push);
    float base = roundf(r.y + r.h / 2 + ft->size * scale * 0.32f + push);
    if (disabled)
        run(ft, tx, base, UI_MUTED, UI_MUTED, 0, 1, label, true);
    else
        gold_run(ft, tx, base, label, false);

    if (show_focus && focus == c.id)
        focus_ring(r, p);
    return c.hit;
}

bool ui_checkbox(float x, float y, float w, const char *label, bool *on)
{
    const float box = 20;
    float lh = ui_line_height(FONT_BODY);
    float h = SDL_max(box, lh);
    /* a finger needs more than the line: on a phone the tick takes taps
     * from 10 design pixels above and below it too */
    float pad = compact ? 10 : 0;
    Control c = control(x, y - pad, x + w, y + h + pad);
    bool hover = c.hover;
    if (c.hit)
        *on = !*on;
    float by = y + (h - box) / 2;
    SDL_FRect r = rect(x, by, box, box);
    float p = gpx();
    edges(r, p, true, x);
    SDL_FRect inside = inset(r, p);
    fill(inside, (UiColor){0x06, 0x08, 0x0a, 0xff});
    if (*on)
        gradient(inset(inside, 2 * p), disabled ? UI_MUTED : UI_YELLOW, disabled ? UI_MUTED : UI_GOLD);
    else if (hover)
        fill(inset(inside, 2 * p), (UiColor){0xff, 0xbe, 0x30, 0x40});
    ui_text(FONT_BODY, x + box + 10, y + (h - lh) / 2, disabled ? UI_MUTED : UI_TEXT, label);
    if (show_focus && focus == c.id)
        focus_ring(r, p);
    return c.hit;
}

void ui_progress(float x, float y, float w, float h, float fraction)
{
    SDL_FRect r = rect(x, y, w, h);
    float p = gpx();
    edges(r, p, true, x);
    SDL_FRect track = inset(r, p);
    fill(track, (UiColor){0x06, 0x08, 0x0a, 0xff});
    SDL_FRect bar = inset(track, p);
    if (fraction >= 0) {
        bar.w = roundf(bar.w * SDL_min(fraction, 1.f));
    } else {
        /* no end known: a piece of bar swings from side to side */
        float t = SDL_GetTicks() / 1000.f, full = bar.w;
        bar.w = roundf(full * 0.25f);
        bar.x = roundf(bar.x + (full - bar.w) * (0.5f - 0.5f * cosf(t * 2.5f)));
    }
    if (bar.w > 0)
        gradient(bar, UI_YELLOW, (UiColor){0xc4, 0x6a, 0x0c, 0xff});
}

void ui_overlay_begin(void)
{
    rescale();
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    nbuttons = 0;
    over_button = false;
    blocked = false;
    disabled = false;
    clip_on = false;
    nquads = 0;
}

bool ui_overlay_end(void)
{
    bool again = released || activated >= 0 || nkeys > 0;
    flush();
    if (shot_path[0])
        save_shot();
    if (over_button != hand_shown) {
        SDL_SetCursor(over_button ? hand_cursor : arrow_cursor);
        hand_shown = over_button;
    }
    if (nbuttons != last_nbuttons)
        focus = -1;
    last_nbuttons = nbuttons;
    released = false;
    click_taken = false;
    activated = -1;
    nkeys = 0;
    wheel_steps = 0;
    if (!held)
        drag_claimed = false;
    return again;
}

void ui_begin(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    nbuttons = 0;
    over_button = false;
    blocked = false;
    disabled = false;
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0xff);
    SDL_RenderClear(renderer);
    SDL_FRect all = rect(0, 0, design_w, design_h);
    SDL_FRect at = rect(picture_at.x, picture_at.y, picture_at.w, picture_at.h);
    bool covered = tex_picture && at.x <= all.x && at.y <= all.y &&
                   at.x + at.w >= all.x + all.w && at.y + at.h >= all.y + all.h;
    if (tex_stone && !covered)
        SDL_RenderTexture(renderer, tex_stone, NULL, &all);
    if (tex_picture)
        SDL_RenderTexture(renderer, tex_picture, NULL, &at);
}

bool ui_end(void)
{
    /* a click or key handled in this frame may have changed what the page
     * shows (a setting's value, another page) after parts of it were drawn */
    bool again = released || activated >= 0 || nkeys > 0;
    flush();
    if (shot_path[0])
        save_shot();
    SDL_RenderPresent(renderer);
    if (over_button != hand_shown) {
        SDL_SetCursor(over_button ? hand_cursor : arrow_cursor);
        hand_shown = over_button;
    }
    if (nbuttons != last_nbuttons)
        focus = -1;               /* another page */
    last_nbuttons = nbuttons;
    released = false;
    click_taken = false;
    activated = -1;
    nkeys = 0;
    wheel_steps = 0;
    if (!held)
        drag_claimed = false;
    return again;
}

/* ---- scrolling ---- */

void ui_scroll_begin(UiScroll *s, float x, float y, float w, float h, float content_h)
{
    const float bar = compact ? 18 : 12, gap = 8;
    float max = content_h > h ? content_h - h : 0;
    bool inside = mouse_x >= x && mouse_x < x + w && mouse_y >= y && mouse_y < y + h;
    if (inside && !blocked)
        s->offset -= wheel_steps * 48;

    float track_x = x + w - bar, thumb_h = max > 0 ? SDL_max(32.f, h * h / content_h) : h;
    float thumb_y = y + (max > 0 ? (h - thumb_h) * s->offset / max : 0);
    /* a new press: on the thumb it drags it, in the list a drag of more
     * than a few pixels moves the list (a finger) and clicks nothing */
    if (held && !s->held) {
        s->start = s->offset;
        s->thumb = max > 0 && down_x >= track_x && down_x < x + w && down_y >= thumb_y && down_y < thumb_y + thumb_h;
        s->list = !s->thumb && down_x >= x && down_x < track_x && down_y >= y && down_y < y + h;
    }
    s->held = held && !blocked;
    if (!s->held) {
        s->thumb = s->list = false;
    } else if (s->thumb && h > thumb_h) {
        s->offset = s->start + (mouse_y - down_y) * max / (h - thumb_h);
    } else if (s->list && max > 0 && (drag_claimed || fabsf(mouse_y - down_y) > 8)) {
        drag_claimed = true;
        s->offset = s->start - (mouse_y - down_y);
    }
    s->offset = s->offset < 0 ? 0 : s->offset > max ? max : s->offset;

    if (max > 0) {
        thumb_y = y + (h - thumb_h) * s->offset / max;
        SDL_FRect track = rect(track_x, y, bar, h), thumb = rect(track_x, thumb_y, bar, thumb_h);
        float p = gpx();
        fill(track, (UiColor){0x06, 0x08, 0x0a, 0xc0});
        fill(thumb, (UiColor){0x5d, 0x61, 0x6d, 0xff});
        edges(inset(thumb, p), 2 * p, s->thumb, track_x);
    }
    flush();
    SDL_FRect r = rect(x, y, w - (max > 0 ? bar + gap : 0), h);
    SDL_SetRenderClipRect(renderer, &(SDL_Rect){(int)r.x, (int)r.y, (int)r.w, (int)r.h});
    clip_on = true;
    clip_x0 = x;
    clip_y0 = y;
    clip_x1 = x + w - (max > 0 ? bar + gap : 0);
    clip_y1 = y + h;
}

void ui_scroll_end(void)
{
    flush();
    SDL_SetRenderClipRect(renderer, NULL);
    clip_on = false;
}
