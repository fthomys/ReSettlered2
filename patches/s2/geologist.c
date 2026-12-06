/* "Geologe" for "Gelehrter" in the German texts (P_GEOLOGIST).
 *
 * The German Gold Edition calls the geologist "Gelehrter" (scholar): the
 * job in DATA\TXT\NAMES.GER, and "Gelehrten rufen" and "Briefe der
 * Gelehrten" in ONGAME.GER. The game looks texts up by ID (FN_TEXT): IDs
 * below 0x10000 are ONGAME, 0x1xxxx NAMES, 0x2xxxx the campaign's letters.
 * Only the first two are changed. The letters keep their wording, since
 * there the word sometimes means scholars ("Unsere Gelehrten haben bereits
 * einen Bauplan entworfen").
 *
 * The English texts say "Geologist" already and never match. */
#include <string.h>

#include "features.h"
#include "menu.h"
#include "patchlist.h"

#define CAMPAIGN_TEXTS 0x20000u
#define MAX_CHANGED    32
#define MAX_TEXT       512

static const struct {
    const char *from, *to;
} words[] = {
    /* longest first, so "Gelehrte" does not take the start of the others */
    {"Gelehrter", "Geologe"},
    {"Gelehrten", "Geologen"},
    {"Gelehrte", "Geologe"},
};

/* the game's texts do not change while it runs: each one is rewritten once */
static struct {
    uint32_t id, game, ours;
} changed[MAX_CHANGED];
static int nchanged;

/* s with the words replaced, into out; false when nothing matched */
static bool rewrite(const char *s, char *out, size_t n)
{
    size_t o = 0;
    bool any = false;
    while (*s && o + 1 < n) {
        size_t k = 0;
        while (k < sizeof words / sizeof words[0] && strncmp(s, words[k].from, strlen(words[k].from)))
            k++;
        if (k == sizeof words / sizeof words[0]) {
            out[o++] = *s++;
            continue;
        }
        size_t len = strlen(words[k].to);
        if (o + len + 1 >= n)
            break;
        memcpy(out + o, words[k].to, len);
        o += len;
        s += strlen(words[k].from);
        any = true;
    }
    out[o] = 0;
    return any;
}

static uint32_t filter(uint32_t id, uint32_t s)
{
    if (id >= CAMPAIGN_TEXTS || !s || !patch_on(P_GEOLOGIST))
        return s;
    for (int i = 0; i < nchanged; i++)
        if (changed[i].id == id && changed[i].game == s)
            return changed[i].ours;
    const char *text = (const char *)(MEM + s);
    if (!strstr(text, "Gelehrte") || strlen(text) >= MAX_TEXT || nchanged == MAX_CHANGED)
        return s;
    char out[MAX_TEXT];
    if (!rewrite(text, out, sizeof out))
        return s;
    uint32_t ours = mod_alloc((uint32_t)strlen(out) + 1);
    memcpy(MEM + ours, out, strlen(out) + 1);
    changed[nchanged].id = id;
    changed[nchanged].game = s;
    changed[nchanged].ours = ours;
    nchanged++;
    DEBUG("geologist: text %#x reads \"%s\" now", id, out);
    return ours;
}

static MenuHook hook = {.filter = filter};

static void init(void)
{
    menu_hook(&hook);
}

MOD("geologist", init);
