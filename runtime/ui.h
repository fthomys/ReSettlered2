/* The launcher window's drawing kit (ui.c), in the look of the game's
 * menus: its pictures behind everything, buttons with the mottled faces
 * and stone edges of the game's own, gold lettering, framed windows.
 *
 * Pages are drawn anew every frame from the launcher's state, and a button
 * says whether it was clicked as it is drawn. Coordinates are in design
 * pixels of a UI_W x UI_H window, the game's 640x480 times 1.25; the kit
 * scales them to the screen and renders text at the screen's real pixel
 * size, so it stays sharp on high density displays. */
#ifndef S2R_UI_H
#define S2R_UI_H

#include <stdbool.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#define UI_W 800
#define UI_H 600
/* the design's height on a phone (ui_compact), its width the screen's but
 * never under that of a 16:9 screen, which the pages need: a squarer
 * screen gets more height instead */
#define UI_COMPACT_H 400
#define UI_COMPACT_W 711
/* a pixel of the game's 640x480 in design pixels */
#define UI_GAME 1.25f

typedef enum {
    FONT_BODY,
    FONT_SMALL,
    FONT_BUTTON,
    FONT_PAGE,                  /* page and window titles, in the logo's blackletter */
    FONT_PAGE_NUMERAL,          /* Roman numeral in page/window titles (Cinzel) */
    FONT_TITLE,                 /* "ReSettlered" */
    FONT_NUMERAL,               /* the title's "II" in Cinzel: the blackletter's I reads as J today */
    FONT_COUNT
} UiFont;

typedef struct {
    uint8_t r, g, b, a;
} UiColor;

/* The game's colours: its yellow-to-orange lettering, light text, and a red
 * that reads on the dark frames for what went wrong. */
#define UI_TEXT   ((UiColor){0xf0, 0xe8, 0xd2, 0xff})
#define UI_MUTED  ((UiColor){0xb4, 0xb0, 0xa2, 0xff})
#define UI_GOLD   ((UiColor){0xff, 0xbe, 0x30, 0xff})
#define UI_YELLOW ((UiColor){0xff, 0xff, 0x00, 0xff})
#define UI_ERROR  ((UiColor){0xff, 0x8f, 0x78, 0xff})

typedef enum {
    BUTTON_GREEN,
    BUTTON_RED,                 /* leaving, like the game's "Programm verlassen" */
} UiButtonStyle;

bool ui_open(const char *title);
/* the kit on a window and renderer of someone else: the game's, for the
 * phone's buttons over the game (hud.c) */
void ui_attach(SDL_Window *w, SDL_Renderer *r);
bool ui_attached(void);
void ui_close(void);
SDL_Window *ui_window(void);
/* the phone's layout, and the design's size: UI_W x UI_H on a computer */
bool ui_compact(void);
float ui_width(void);
float ui_height(void);

/* every event goes here before the frame that reacts to it */
void ui_event(const SDL_Event *e);
void ui_begin(void);
/* Overlay pass on top of an already-drawn game frame (no clear, no present) */
void ui_overlay_begin(void);
bool ui_overlay_end(void);
/* Clears pending mouse/key/focus state when an overlay opens or closes */
void ui_reset_input(void);
/* True when a fresh click released outside the given design rectangle */
bool ui_clicked_outside(float x, float y, float w, float h);
/* true when the frame handled input, so the next one should follow at once
 * to show what it changed */
bool ui_end(void);
/* k was pressed since the last frame, and no focused button took it */
bool ui_key(SDL_Keycode k);
/* Forgets the keys of this frame, for a window that opens in answer to one:
 * the Enter that pressed Play would otherwise also press its OK. */
void ui_drop_keys(void);
/* for test scripts: a click at x, y (design pixels), a key, and a
 * screenshot of the next frame as a PNG file */
void ui_click(float x, float y);
void ui_press(SDL_Keycode k);
/* the mouse wheel turned by steps (away from the player > 0) at x, y */
void ui_wheel(float x, float y, float steps);
void ui_shot(const char *path);

/* The picture behind the page: a picture of the game (w x h ARGB, copied),
 * or NULL for the dark stone the launcher has before the game is there. */
void ui_backdrop(const uint32_t *argb, int w, int h);
/* Tile texture for ui_frame_textured() (e.g. the game's in-game window
 * background patter01); a procedural match is used until one is supplied. */
void ui_panel_tile(const uint32_t *argb, int w, int h);
/* where the picture goes, in design pixels; the stone shows around it */
void ui_backdrop_at(float x, float y, float w, float h);
/* Darkens what is drawn so far, for a window above the page; buttons drawn
 * while ui_block is on do nothing and take no focus. */
void ui_dim(void);
void ui_block(bool on);
/* Widgets drawn while ui_disabled is on are grey, do nothing and take no
 * focus: a sub-patch whose parent is off */
void ui_disabled(bool on);

/* Text: x, y is the top left of the line, drawn with a dark shadow so it
 * reads on the game's pictures. Returns the width. */
float ui_text(UiFont f, float x, float y, UiColor c, const char *s);
/* in the game's yellow to orange, top to bottom */
float ui_gold(UiFont f, float x, float y, const char *s);
float ui_text_width(UiFont f, const char *s);
float ui_line_height(UiFont f);
/* the title in the logo's gold, shaded from top to bottom */
void ui_title(float x, float y, const char *s);
float ui_title_width(const char *s);
/* Text wrapped at width w, at spaces or, for a long path, anywhere;
 * returns the height it takes. ui_paragraph_height only measures. */
float ui_paragraph(UiFont f, float x, float y, float w, UiColor c, const char *s);
float ui_paragraph_height(UiFont f, float w, const char *s);

void ui_logo(float x, float y, float size);
/* A window as the game frames them: stone edges, a dark inside. The title
 * goes in gold on its top bar; returns the y where the inside starts. */
float ui_frame(float x, float y, float w, float h, const char *title);
/* Same frame with the game's mottled green in-game window texture inside. */
float ui_frame_textured(float x, float y, float w, float h, const char *title);
/* true when clicked, or chosen with the keyboard (Tab, then Enter) */
bool ui_button(float x, float y, float w, float h, const char *label, UiButtonStyle style);
/* a box with a label beside it; flips *on when clicked */
bool ui_checkbox(float x, float y, float w, const char *label, bool *on);
/* A list taller than its room: the mouse wheel, a scroll bar at the right
 * and, on a phone, dragging the list move it. Between ui_scroll_begin and
 * ui_scroll_end everything is cut to the room and takes clicks only
 * there; draw the list at y - s->offset. */
typedef struct {
    float offset;               /* design pixels scrolled down */
    float start;                /* offset when the press began */
    bool held, thumb, list;
} UiScroll;
void ui_scroll_begin(UiScroll *s, float x, float y, float w, float h, float content_h);
void ui_scroll_end(void);
/* fraction from 0 to 1, or below 0 for a task of unknown length */
void ui_progress(float x, float y, float w, float h, float fraction);

#endif
