/* The language of ReSettlered II's own texts (rt.h): the one chosen in the
 * launcher's language window, else the first of the system's preferred
 * languages there is a table for, else the game's own. */
#include <SDL3/SDL.h>
#include <string.h>

#include "rt.h"

const Language languages[LANG_COUNT] = {
    [LANG_EN] = {"en", "English", "%Y-%m-%d %H:%M"},
    [LANG_DE] = {"de", "Deutsch", "%d.%m.%Y %H:%M"},
    [LANG_IT] = {"it", "Italiano", "%d/%m/%Y %H:%M"},
};

#define SET_LANGUAGE "launcher_language"

/* the game thread asks for texts while the window thread changes the choice */
static SDL_AtomicInt chosen = {-1};     /* the player's or the system's; -1 without one of ours */
static SDL_AtomicInt game = {LANG_EN};

static int by_code(const char *code)
{
    for (int i = 0; i < LANG_COUNT; i++)
        if (!strcmp(code, languages[i].code))
            return i;
    return -1;
}

static int from_system(void)
{
    int n = 0, lang = -1;
    SDL_Locale **loc = SDL_GetPreferredLocales(&n);
    for (int i = 0; loc && i < n && lang < 0; i++)
        if (loc[i]->language)
            lang = by_code(loc[i]->language);
    SDL_free(loc);
    return lang;
}

void language_load(void)
{
    /* settings written before the codes hold a number */
    static const int numbered[] = {LANG_EN, LANG_DE, LANG_IT};
    char set[24];
    int lang = -1;
    if (settings_get_text(SET_LANGUAGE, set, sizeof set)) {
        lang = by_code(set);
        if (lang < 0 && set[0] >= '0' && set[0] <= '2' && !set[1])
            lang = numbered[set[0] - '0'];
    }
    /* a headless run shows the same language on every machine, but the
     * player reads what the setup step says */
    if (lang < 0 && (!opt_headless || opt_prepare))
        lang = from_system();
    SDL_SetAtomicInt(&chosen, lang);
}

void language_choose(int lang)
{
    settings_set_text(SET_LANGUAGE, languages[lang].code);
    SDL_SetAtomicInt(&chosen, lang);
}

int language_now(void)
{
    int lang = SDL_GetAtomicInt(&chosen);
    return lang >= 0 ? lang : SDL_GetAtomicInt(&game);
}

void platform_set_language(int german)
{
    SDL_SetAtomicInt(&game, german ? LANG_DE : LANG_EN);
}
