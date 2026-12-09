/* Picks the table of lang.h for the language of runtime/language.c. */
#include "lang.h"
#include "mod.h"

const char *lang(LangText id)
{
    static const char *const *const tables[LANG_COUNT] = {
        [LANG_EN] = lang_en, [LANG_DE] = lang_de, [LANG_IT] = lang_it,
    };
    const char *const *table = tables[language_now()];
    return table && table[id] ? table[id] : lang_en[id];
}
