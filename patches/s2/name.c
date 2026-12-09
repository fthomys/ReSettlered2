/* "ReSettlered II - Linux x86-64 - <git revision>" on the main menu, one line
 * above the game's "© BlueByte 1997 - Deutsch - V1.51" and made the same
 * way, as a text widget in the same style, so it gets the game's font and
 * colour.
 *
 * The copyright line is text 0x163 in a widget at x 0, y 460, 270 wide.
 * Text widgets centre their text, so the new widget is exactly as wide as
 * its text and starts where the copyright text starts, which makes the two
 * lines flush left. */
#include <stdio.h>

#include "menu.h"

#define TEXT_COPYRIGHT 0x163
#define LINE_X      0
#define LINE_Y      460
#define LINE_W      270
#define LINE_H      20

static uint32_t text;

static void built(uint32_t page, int number)
{
    if (number != PAGE_MAIN)
        return;
    EAX = TEXT_COPYRIGHT;
    MOD_CALL(FN_TEXT);
    int theirs = menu_text_width(EAX, STYLE_TEXT);
    int ours = menu_text_width(text, STYLE_TEXT);
    int x = LINE_X, w = LINE_W;
    if (theirs > 0 && ours > 0 && theirs <= LINE_W) {
        x = LINE_X + (LINE_W - theirs) / 2;
        w = ours;
    }
    menu_add_text(page, x, LINE_Y - LINE_H, w, LINE_H, STYLE_TEXT, text);
}

static MenuHook hook = {.built = built};

static void init(void)
{
    char s[64];
    snprintf(s, sizeof s, "ReSettlered II - %s %s - %s", rt_platform, rt_arch, rt_version);
    text = menu_string(s, sizeof s);
    menu_hook(&hook);
}

MOD("name", init);
