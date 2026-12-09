/* Player preferences of the runtime (not of the game), as key=value lines
 * in settings.ini in SDL's per-user preferences directory:
 * ~/.local/share/ReSettlered2 on Linux, %APPDATA%\ReSettlered2 on Windows,
 * ~/Library/Application Support/ReSettlered2 on macOS. Headless runs
 * neither read nor write it, so tests do not depend on or change a
 * player's setup. */
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "rt.h"

/* the patches alone take some twenty, and a key past the end was lost
 * without a word */
#define MAX_KEYS 128

/* numbers but for the language, which is its code */
static struct {
    char key[32];
    char value[24];
} items[MAX_KEYS];
static int nitems;
static char path[1024];
/* the game thread and the window thread both change settings */
static SDL_Mutex *lock;

/* the key's index, or nitems; with the lock held */
static int find(const char *key)
{
    int i = 0;
    while (i < nitems && strcmp(items[i].key, key))
        i++;
    return i;
}

/* On Android the window and the game share one process, so this runs a
 * second time when the game starts. Each key is kept once: appended again,
 * the copy settings_get read was another than the one settings_set
 * changed, and no switch in the window or the game's pages took effect.
 * Files that run wrote hold each key twice or more; the last line wins, as
 * it did in settings_get, and the next write leaves one line per key. */
void settings_load(void)
{
    if (!lock)
        lock = SDL_CreateMutex();
    /* headless runs without --user-dir keep settings in memory */
    const char *dir = user_dir();
    if (!dir)
        return;
    snprintf(path, sizeof path, "%ssettings.ini", dir);
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    SDL_LockMutex(lock);
    char line[128];
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (!eq || line[0] == '#')
            continue;
        *eq = 0;
        if (strlen(line) >= sizeof items[0].key)
            continue;
        int i = find(line);
        if (i == nitems) {
            if (nitems == MAX_KEYS)
                continue;
            memcpy(items[nitems++].key, line, strlen(line) + 1);
        }
        snprintf(items[i].value, sizeof items[i].value, "%.*s", (int)strcspn(eq + 1, "\r\n"), eq + 1);
    }
    SDL_UnlockMutex(lock);
    fclose(f);
}

int settings_get(const char *key, int fallback)
{
    SDL_LockMutex(lock);
    int i = find(key);
    int value = i < nitems ? atoi(items[i].value) : fallback;
    SDL_UnlockMutex(lock);
    return value;
}

/* a copy, as the other thread may change the value meanwhile */
bool settings_get_text(const char *key, char *out, size_t n)
{
    SDL_LockMutex(lock);
    int i = find(key);
    if (i < nitems)
        snprintf(out, n, "%s", items[i].value);
    SDL_UnlockMutex(lock);
    return i < nitems;
}

/* Headless runs keep the value for the run but write nothing */
void settings_set_text(const char *key, const char *value)
{
    SDL_LockMutex(lock);
    int i = find(key);
    if (i == nitems && nitems < MAX_KEYS)
        snprintf(items[nitems++].key, sizeof items[0].key, "%s", key);
    else if (i == nitems)
        WARN("settings: no room for %s", key);
    if (i < nitems)
        snprintf(items[i].value, sizeof items[i].value, "%s", value);
    FILE *f = path[0] ? fopen(path, "w") : NULL;
    if (f) {
        for (int k = 0; k < nitems; k++)
            fprintf(f, "%s=%s\n", items[k].key, items[k].value);
        fclose(f);
    } else if (path[0]) {
        WARN("cannot write %s", path);
    }
    SDL_UnlockMutex(lock);
}

void settings_set(const char *key, int value)
{
    char text[16];
    snprintf(text, sizeof text, "%d", value);
    settings_set_text(key, text);
}
