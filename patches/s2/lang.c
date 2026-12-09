/* Picks the table of lang.h for the language the launcher resolved
 * (ui_language: 0 English, 1 German, 2 Italian), else the game's language
 * word. */
#include "lang.h"
#include "addr.h"
#include "mod.h"

const char *lang(LangText id)
{
    static const char *const *tables[] = {lang_en, lang_de, lang_it};
    int lang = settings_get("ui_language", -1);
    if (lang < 0)
        lang = RW(LANGUAGE) == 1;
    const char *const *table = lang >= 0 && lang < 3 ? tables[lang] : lang_en;
    return table[id] ? table[id] : lang_en[id];
}
