/* The menu hooks of menu.h. See there for why this file exists.
 *
 * Every hook runs with the registers of the replaced function saved and
 * restored around it, so a hook may call game functions freely. */

#include "features.h"
#include "menu.h"


static MenuHook *hooks;
static uint32_t rect, measure;

void menu_hook(MenuHook *h)
{
    h->next = hooks;
    hooks = h;
}

static void init(void)
{
    rect = mod_alloc(8);
    measure = mod_alloc(0x18);
}

MOD("menu", init);

uint32_t menu_string(const char *s, uint32_t size)
{
    uint32_t a = mod_alloc(size);
    menu_set_string(a, size, s);
    return a;
}

/* The game's fonts follow code page 437. The letters of the languages
 * the game knows are there; anything else becomes "?". */
static const struct {
    uint16_t code;
    uint8_t cp437;
} cp437[] = {
    {0xc7, 0x80}, {0xfc, 0x81}, {0xe9, 0x82}, {0xe2, 0x83}, {0xe4, 0x84},
    {0xe0, 0x85}, {0xe5, 0x86}, {0xe7, 0x87}, {0xea, 0x88}, {0xeb, 0x89},
    {0xe8, 0x8a}, {0xef, 0x8b}, {0xee, 0x8c}, {0xec, 0x8d}, {0xc4, 0x8e},
    {0xc5, 0x8f}, {0xc9, 0x90}, {0xe6, 0x91}, {0xc6, 0x92}, {0xf4, 0x93},
    {0xf6, 0x94}, {0xf2, 0x95}, {0xfb, 0x96}, {0xf9, 0x97}, {0xff, 0x98},
    {0xd6, 0x99}, {0xdc, 0x9a}, {0xa3, 0x9c}, {0xe1, 0xa0}, {0xed, 0xa1},
    {0xf3, 0xa2}, {0xfa, 0xa3}, {0xf1, 0xa4}, {0xd1, 0xa5}, {0xbf, 0xa8},
    {0xa1, 0xad}, {0xab, 0xae}, {0xbb, 0xaf}, {0xdf, 0xe1}, {0xb0, 0xf8},
};

static uint8_t to_cp437(uint32_t code)
{
    if (code < 0x80)
        return (uint8_t)code;
    for (size_t i = 0; i < sizeof cp437 / sizeof cp437[0]; i++)
        if (cp437[i].code == code)
            return cp437[i].cp437;
    return '?';
}

void menu_utf8(char *out, size_t size, const uint8_t *s, size_t n)
{
    size_t k = 0;
    for (size_t i = 0; i < n && s[i] && k + 3 < size; i++) {
        uint32_t code = s[i] < 0x80 ? s[i] : '?';
        for (size_t j = 0; s[i] >= 0x80 && j < sizeof cp437 / sizeof cp437[0]; j++)
            if (cp437[j].cp437 == s[i])
                code = cp437[j].code;
        if (code < 0x80) {
            out[k++] = (char)code;
        } else {
            out[k++] = (char)(0xc0 | code >> 6);
            out[k++] = (char)(0x80 | (code & 0x3f));
        }
    }
    out[k] = 0;
}

/* s is UTF-8 */
void menu_set_string(uint32_t str, uint32_t size, const char *s)
{
    const uint8_t *p = (const uint8_t *)s;
    uint32_t n = 0;
    while (*p && n + 1 < size) {
        uint32_t code = *p++;
        int more = code >= 0xf0 ? 3 : code >= 0xe0 ? 2 : code >= 0xc0 ? 1 : 0;
        if (more)
            code &= 0x3f >> more;
        for (; more && (*p & 0xc0) == 0x80; more--)
            code = code << 6 | (*p++ & 0x3f);
        WB(str + n++, to_cp437(code));
    }
    WB(str + n, 0);
}

/* 0x44fa70 builds a text widget from a string (it keeps a copy) inside
 * the rectangle EDX; 0x46101f adds a widget to a page. */
void menu_add_text(uint32_t page, int x, int y, int w, int h, int style, uint32_t str)
{
    WW(rect + 0, (uint16_t)x);
    WW(rect + 2, (uint16_t)y);
    WW(rect + 4, (uint16_t)w);
    WW(rect + 6, (uint16_t)h);
    EAX = 0x1a;
    MOD_CALL(FN_WIDGET_ALLOC);
    if (!EAX)
        return;
    EDX = rect;
    EBX = str;
    ECX = (uint32_t)style;
    PUSH32(0);
    MOD_CALL(FN_TEXT_NEW);
    EDX = EAX;
    EAX = page;
    MOD_CALL(FN_MENU_ADD);
}

/* Descriptor layout as at 0x5fd7cc: x, y, w, h, text ID (32 bits),
 * style, item, help text ID (32 bits) */
void menu_button_desc(uint32_t desc, int x, int y, int w, int h,
                      uint32_t text_id, int style, uint16_t item)
{
    WW(desc + 0, (uint16_t)x);
    WW(desc + 2, (uint16_t)y);
    WW(desc + 4, (uint16_t)w);
    WW(desc + 6, (uint16_t)h);
    WD(desc + 8, text_id);
    WW(desc + 12, (uint16_t)style);
    WW(desc + 14, item);
    WD(desc + 16, text_id);
}

void menu_add_buttons(uint32_t page, uint32_t descs, int count)
{
    EAX = page;
    EDX = (uint32_t)count;
    EBX = descs;
    MOD_CALL(FN_MENU_BUTTONS);
}

/* 0x494b7c measures with a text context of which only the font matters.
 * The width is in AX; the upper half of EAX is left over from the glyph
 * lookup. */
int menu_text_width(uint32_t str, int style)
{
    uint32_t font = RD(FONTS + 4u * RW(TEXT_STYLES + 34u * (uint32_t)style));
    if (!font)
        return -1;
    memset(MEM + measure, 0, 0x18);
    WD(measure + 4, font);
    EAX = measure;
    EDX = str;
    MOD_CALL(FN_TEXT_WIDTH);
    return (int16_t)AX;
}

void menu_show(uint32_t page, int number)
{
    EAX = page;
    EDX = (uint32_t)number;
    MOD_CALL(FN_MENU_SHOW);
}

/* Builds the page in EAX; its number is at +0xc8 */
MOD_REPLACE(FN_MENU_BUILD)
{
    uint32_t page = EAX;
    int number = RW(page + 0xc8);
    unlock_before_build(page);
    MOD_ORIGINAL(FN_MENU_BUILD);
    CPU saved = cpu;
    for (MenuHook *h = hooks; h; h = h->next)
        if (h->built)
            h->built(page, number);
    cpu = saved;
}

/* Menu events: EAX page, BX item, one stack argument, EAX 0 when handled */
MOD_REPLACE(FN_MENU_EVENT)
{
    uint32_t page = EAX;
    uint16_t item = BX;
    CPU saved = cpu;
    for (MenuHook *h = hooks; h; h = h->next) {
        if (h->event && h->event(page, &item)) {
            cpu = saved;
            EAX = 0;
            MOD_RETURN(4);
        }
    }
    cpu = saved;
    BX = item;
    MOD_ORIGINAL(FN_MENU_EVENT);
}

/* Text by ID (EAX), returns a string */
MOD_REPLACE(FN_TEXT)
{
    uint32_t id = EAX, ret = RD(ESP);
    for (MenuHook *h = hooks; h; h = h->next) {
        uint32_t s = h->text ? h->text(id, ret) : 0;
        if (s) {
            EAX = s;
            MOD_RETURN(0);
        }
    }
    MOD_ORIGINAL(FN_TEXT);
    for (MenuHook *h = hooks; h; h = h->next)
        if (h->filter)
            EAX = h->filter(id, EAX);
}

/* Loads the background picture that goes with the page number in EAX */
MOD_REPLACE(FN_MENU_BACKGROUND)
{
    uint32_t page = EAX;
    uint16_t number = RW(page + 0xc8);
    if (number < PAGE_FIRST_OURS) {
        MOD_ORIGINAL(FN_MENU_BACKGROUND);
        return;
    }
    WW(page + 0xc8, PAGE_OPTIONS);
    MOD_ORIGINAL(FN_MENU_BACKGROUND);
    WW(page + 0xc8, number);
}
