/* The game's menu pages, shared by the patches in this directory.
 *
 * A game function can be replaced only once, but several patches extend
 * the menus: menu.c replaces the page builder (0x45f8da), the menu event
 * handler (0x45ee7a), the text lookup (0x4508a8) and the background loader
 * (0x4610a9) and calls the hooks the other files register here. The
 * helpers create widgets the way the game's own page builder does. */
#ifndef S2R_MENU_H
#define S2R_MENU_H

#include "addr.h"
#include "mod.h"

#define PAGE_MAIN        1
#define PAGE_OPTIONS     4
#define PAGE_RESOLUTION  5
/* Page numbers from here on are ours; the game builds nothing for them
 * and they get the background of the options page. */
#define PAGE_FIRST_OURS  12

/* Text styles: 0 plain, 5 page title; button styles: 3 green, 1 red,
 * 4 grey with grey letters (0 is grey with yellow ones, 7 bright green) */
#define STYLE_TEXT   0
#define STYLE_TITLE  5
#define STYLE_GREEN  3
#define STYLE_RED    1
#define STYLE_GREY   4

#define BUTTON_DESC_SIZE 20

typedef struct MenuHook {
    /* Page `page` with number `number` has been built: add widgets. */
    void (*built)(uint32_t page, int number);
    /* Menu item *item was chosen on `page`. Return true when handled;
     * or change *item and return false to let the game handle that one. */
    bool (*event)(uint32_t page, uint16_t *item);
    /* Text for an ID as a guest string, 0 if the ID is not this hook's.
     * `ret` is the lookup's return address, to tell callers apart. */
    uint32_t (*text)(uint32_t id, uint32_t ret);
    /* The game's own text s for an ID, as a guest string: return another
     * to show instead, or s. Asked after `text` found nothing. */
    uint32_t (*filter)(uint32_t id, uint32_t s);
    struct MenuHook *next;
} MenuHook;

void menu_hook(MenuHook *h);

/* A guest string of `size` bytes holding s (UTF-8, cut to fit), in the
 * code page of the game's fonts */
uint32_t menu_string(const char *s, uint32_t size);
void menu_set_string(uint32_t str, uint32_t size, const char *s);
/* The other way: up to n bytes of code page 437 text (a copy of a game
 * string) as UTF-8, for the world outside the game */
void menu_utf8(char *out, size_t size, const uint8_t *s, size_t n);

/* Widgets on a page under construction. Text widgets centre their text
 * in the rectangle. */
void menu_add_text(uint32_t page, int x, int y, int w, int h, int style, uint32_t str);
void menu_add_buttons(uint32_t page, uint32_t descs, int count);
void menu_button_desc(uint32_t desc, int x, int y, int w, int h,
                      uint32_t text_id, int style, uint16_t item);
int menu_text_width(uint32_t str, int style);

/* Switch the menu to another page, rebuilding it */
void menu_show(uint32_t page, int number);

#endif
