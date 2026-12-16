/* The phone's touch buttons: Speed (V, 1x, 2x, 4x, patches/s2/speed.c) and
 * Pause (P), keys a phone does not have. Everything else the game reaches
 * by touch (touch.c: tap, hold or two-finger tap for the right button,
 * drag, pinch), so the game keeps the whole screen and the two buttons
 * sit half transparent in its top right corner, over the map's frame.
 * They are drawn with the launcher's kit (ui.c) into a layer of their own,
 * which is then laid over the game with less alpha.
 *
 * The menus are 640x480 pictures: there the buttons are gone, and the
 * sides of a wide screen show the picture itself, blurred and dark. */
#ifdef __ANDROID__

#include <math.h>

#include <SDL3/SDL.h>

#include "launcher.h"
#include "rt.h"
#include "ui.h"

/* in design pixels of ui.c's phone layout (400 high) */
#define BTN_W 84.f
#define BTN_H 40.f
#define BTN_GAP 6.f
#define BTN_TOP 10.f
#define BTN_RIGHT 14.f
#define BTN_ALPHA 0xb0

static SDL_Window *window;
static SDL_Renderer *renderer;
static SDL_Texture *layer;
static SDL_FRect game_at;           /* the game's picture, in window pixels */
static int frame_w, frame_h;
static SDL_FingerID btn_finger;
static bool btn_held;
static bool btn_shown;

void hud_init(SDL_Window *w, SDL_Renderer *r)
{
    window = w;
    renderer = r;
    ui_attach(w, r);
}

static void press(int scancode)
{
    input_push_key(scancode, true);
    input_push_key(scancode, false);
}

/* the buttons' area in window pixels */
static SDL_FRect buttons_at(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    float s = ph / ui_height();
    float w = (2 * BTN_W + BTN_GAP) * s;
    return (SDL_FRect){pw - BTN_RIGHT * s - w, BTN_TOP * s, w, BTN_H * s};
}

static void draw_buttons(void)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    if (layer && (layer->w != pw || layer->h != ph)) {
        SDL_DestroyTexture(layer);
        layer = NULL;
    }
    if (!layer) {
        layer = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, pw, ph);
        if (!layer)
            return;
        SDL_SetTextureBlendMode(layer, SDL_BLENDMODE_BLEND);
        SDL_SetTextureAlphaMod(layer, BTN_ALPHA);
    }
    SDL_Texture *target = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, layer);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
    SDL_RenderClear(renderer);
    float x = ui_width() - BTN_RIGHT - 2 * BTN_W - BTN_GAP;
    if (ui_button(x, BTN_TOP, BTN_W, BTN_H, tr(T_HUD_SPEED), BUTTON_GREEN))
        press(0x2f);
    if (ui_button(x + BTN_W + BTN_GAP, BTN_TOP, BTN_W, BTN_H, tr(T_HUD_PAUSE), BUTTON_GREEN))
        press(0x19);
    SDL_SetRenderTarget(renderer, target);
    SDL_RenderTexture(renderer, layer, NULL, NULL);
}

/* The sides of a menu picture on a wide screen: the picture shrunk to
 * 24x18 in two steps and stretched back with linear filtering, darkened,
 * with a shadow along the picture's edges. */
static void blurred_sides(SDL_Texture *tex, SDL_FRect area, SDL_FRect pic)
{
    static SDL_Texture *half, *tiny;
    if (!half) {
        half = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 64, 48);
        tiny = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 24, 18);
        if (!half || !tiny)
            return;
        SDL_SetTextureScaleMode(half, SDL_SCALEMODE_LINEAR);
        SDL_SetTextureScaleMode(tiny, SDL_SCALEMODE_LINEAR);
    }
    if (!tiny)
        return;
    SDL_ScaleMode mode;
    SDL_GetTextureScaleMode(tex, &mode);
    SDL_SetTextureScaleMode(tex, SDL_SCALEMODE_LINEAR);
    SDL_Texture *target = SDL_GetRenderTarget(renderer);
    SDL_SetRenderTarget(renderer, half);
    SDL_RenderTexture(renderer, tex, NULL, NULL);
    SDL_SetRenderTarget(renderer, tiny);
    SDL_RenderTexture(renderer, half, NULL, NULL);
    SDL_SetRenderTarget(renderer, target);
    SDL_SetTextureScaleMode(tex, mode);
    /* as wide as the area, cut at the top and bottom */
    float h = area.w * 3 / 4;
    SDL_FRect at = {area.x, area.y + (area.h - h) / 2, area.w, h};
    SDL_Rect clip = {(int)area.x, (int)area.y, (int)area.w, (int)area.h};
    SDL_SetRenderClipRect(renderer, &clip);
    SDL_RenderTexture(renderer, tiny, NULL, &at);
    SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0x68);
    SDL_RenderFillRect(renderer, &area);
    float step = SDL_max(2.f, roundf(area.h / 320));
    for (int i = 0; i < 8; i++) {
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, (Uint8)(0x60 - i * 0x0c));
        SDL_RenderFillRect(renderer, &(SDL_FRect){pic.x - (i + 1) * step, pic.y, step, pic.h});
        SDL_RenderFillRect(renderer, &(SDL_FRect){pic.x + pic.w + i * step, pic.y, step, pic.h});
    }
    SDL_SetRenderClipRect(renderer, NULL);
}

void hud_turn_hint(void)
{
    float w = 520, pad = 30;
    float h = 84 + ui_paragraph_height(FONT_BODY, w - 2 * pad, tr(T_TURN_TEXT)) + pad;
    float x = (ui_width() - w) / 2;
    ui_dim();
    float y = ui_frame(x, (ui_height() - h) / 2, w, h, tr(T_TURN_TITLE));
    ui_paragraph(FONT_BODY, x + pad, y + 10, w - 2 * pad, UI_TEXT, tr(T_TURN_TEXT));
}

void hud_present(SDL_Texture *tex, int fw, int fh)
{
    int pw, ph;
    SDL_GetWindowSizeInPixels(window, &pw, &ph);
    btn_shown = !(fw == 640 && fh == 480);
    bool upright = android_upright();
    rt_pause(RT_PAUSE_UPRIGHT, upright);
    ui_begin();
    if (upright) {
        hud_turn_hint();
        ui_end();
        return;
    }
    if (tex && fw > 0 && fh > 0) {
        float s = SDL_min((float)pw / fw, (float)ph / fh);
        game_at = (SDL_FRect){floorf((pw - fw * s) / 2), floorf((ph - fh * s) / 2), fw * s, fh * s};
        /* The game's width is the screen's rounded down to 8 pixels, which
         * leaves a few pixels at the sides; filled with the blurred map
         * they shimmer as the map scrolls. A stretch of under 2% is not
         * seen, so the picture takes the whole screen then. */
        if (game_at.w < pw && game_at.w >= pw * 0.98f && game_at.h >= ph - 1) {
            game_at.x = 0;
            game_at.w = (float)pw;
        }
        if (!btn_shown && game_at.w < pw - 2)
            blurred_sides(tex, (SDL_FRect){0, 0, (float)pw, (float)ph}, game_at);
        platform_draw_map_bg(game_at.x, game_at.y, game_at.w / fw, game_at.h / fh);
        SDL_RenderTexture(renderer, tex, NULL, &game_at);
        /* the map moved on by the fraction the game could not scroll */
        platform_draw_map_layer(game_at.x, game_at.y, game_at.w / fw, game_at.h / fh);
        frame_w = fw;
        frame_h = fh;
    }
    if (overlay_is_open())
        overlay_draw(false);
    else if (btn_shown)
        draw_buttons();
    stats_draw(renderer);
    ui_end();
}

/* a finger as ui.c's mouse, in window coordinates */
static void as_mouse(SDL_EventType type, float x, float y)
{
    float d = SDL_GetWindowPixelDensity(window);
    if (d <= 0)
        d = 1;
    SDL_Event m = {0};
    m.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        m.motion.x = x / d;
        m.motion.y = y / d;
    } else {
        m.button.button = SDL_BUTTON_LEFT;
        m.button.x = x / d;
        m.button.y = y / d;
    }
    ui_event(&m);
}

bool hud_event(union SDL_Event *e)
{
    if (e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
        ui_event(e);
        return false;
    }
    if (e->type != SDL_EVENT_FINGER_DOWN && e->type != SDL_EVENT_FINGER_MOTION &&
        e->type != SDL_EVENT_FINGER_UP && e->type != SDL_EVENT_FINGER_CANCELED)
        return false;
    /* a finger on the hint must not reach the game; lifting one still does */
    if (android_upright() && (e->type == SDL_EVENT_FINGER_DOWN || e->type == SDL_EVENT_FINGER_MOTION))
        return true;
    /* in window pixels: platform_sdl.c draws without SDL's logical size here */
    float x = e->tfinger.x, y = e->tfinger.y;
    if (overlay_is_open()) {
        if (e->type == SDL_EVENT_FINGER_DOWN) {
            as_mouse(SDL_EVENT_MOUSE_MOTION, x, y);
            as_mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
        } else if (e->type == SDL_EVENT_FINGER_MOTION) {
            as_mouse(SDL_EVENT_MOUSE_MOTION, x, y);
        } else {
            if (e->type == SDL_EVENT_FINGER_CANCELED)
                x = y = -1000;
            as_mouse(SDL_EVENT_MOUSE_BUTTON_UP, x, y);
            as_mouse(SDL_EVENT_MOUSE_MOTION, -1000, -1000);
        }
        return true;
    }
    SDL_FRect b = buttons_at();
    if (e->type == SDL_EVENT_FINGER_DOWN && btn_shown && !btn_held && x >= b.x && x < b.x + b.w &&
        y >= b.y && y < b.y + b.h) {
        btn_finger = e->tfinger.fingerID;
        btn_held = true;
        as_mouse(SDL_EVENT_MOUSE_MOTION, x, y);
        as_mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, x, y);
        return true;
    }
    if (btn_held && e->tfinger.fingerID == btn_finger) {
        if (e->type == SDL_EVENT_FINGER_MOTION) {
            as_mouse(SDL_EVENT_MOUSE_MOTION, x, y);
        } else {
            /* a cancelled touch must not click */
            if (e->type == SDL_EVENT_FINGER_CANCELED)
                x = y = -1000;
            as_mouse(SDL_EVENT_MOUSE_BUTTON_UP, x, y);
            as_mouse(SDL_EVENT_MOUSE_MOTION, -1000, -1000);
            btn_held = false;
        }
        return true;
    }
    if (game_at.w <= 0 || game_at.h <= 0)
        return true;
    e->tfinger.x = (x - game_at.x) * frame_w / game_at.w;
    e->tfinger.y = (y - game_at.y) * frame_h / game_at.h;
    return false;
}

#endif
