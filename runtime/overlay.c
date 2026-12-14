/* Live in-game ReSettlered II options overlay (Settings, Patches, Keys).
 *
 * Drawn over the running game with ui.c so every display and comfort setting
 * can be changed mid-match without leaving the game or losing the dialog when
 * a live UI-scale change rebuilds Settlers II's screen and windows.
 *
 * Triggered from the "ReSettlered II" button added to the game's in-game
 * Options window (patches/s2/options.c) or via Alt+O, in the language of
 * language.c. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL3/SDL.h>

#include "patchlist.h"
#include "rt.h"
#include "ui.h"

typedef enum {
    OV_TAB_SETTINGS,
    OV_TAB_PATCHES,
    OV_TAB_KEYS,
    OV_TAB_COUNT
} OverlayTab;

typedef enum {
    OT_SETTINGS,
    OT_PATCHES,
    OT_KEYS,
    OT_CLOSE,
    OT_ON,
    OT_OFF,
    OT_FULLSCREEN,
    OT_DYNAMIC_RES,
    OT_UI_SCALE,
    OT_MAP_SCALE,
    OT_SCALE_AUTO,
    OT_SCALE_MATCH_UI,
    OT_SCALING,
    OT_SHARP,
    OT_SMOOTH,
    OT_MUSIC,
    OT_MUSIC_AUTO,
    OT_MUSIC_FM,
    OT_MUSIC_GM,
    OT_MUSIC_DS,
    OT_DISCORD,
    OT_SHOW_FPS,
    OT_LIVE_SIZE,
    OT_GROUP_COMFORT,
    OT_GROUP_GAME,
    OT_GROUP_FIX,
    OT_GROUP_CHEAT,
    OT_CAMERA_KEYS,
    OT_CAMERA_SPEED,
    OT_SLOW,
    OT_NORMAL,
    OT_FAST,
    OT_MIDDLE_DRAG,
    OT_DRAG_BOARD,
    OT_DRAG_BOARD_TOUCH,
    OT_WHEEL_ZOOM,
    OT_WHEEL_ZOOM_TOUCH,
    OT_POINTER_STAYS,
    OT_ACTIVITY_FOCUS,
    OT_SMOOTH_SCROLL,
    OT_SMOOTH_FIGURES,
    OT_DISPLAY_PACE,
    OT_MAX_FPS,
    OT_FPS_DISPLAY,
    OT_SPEED,
    OT_SPEED_TOUCH,
    OT_SPEED_START,
    OT_MUSIC_SHUFFLE,
    OT_SHUFFLE_ROUNDS,
    OT_SEAFARING,
    OT_HARBOUR_SITES,
    OT_SHIP_FIXES,
    OT_FIX_SHARE,
    OT_FIX_WANT,
    OT_FIX_ANCHOR,
    OT_ALL_CHAPTERS,
    OT_ALL_LANDS,
    OT_RISK_TITLE,
    OT_RISK_TEXT,
    OT_RISK_CONFIRM,
    OT_RISK_CANCEL,
    OT_KEY_SPEED,
    OT_KEY_ARROWS,
    OT_KEY_BUILDING_STATUS,
    OT_KEY_MIDDLE,
    OT_KEY_RIGHT,
    OT_KEY_WHEEL,
    OT_KEY_FULLSCREEN,
    OT_KEY_OPTIONS,
    OT_KEY_SCREENSHOT,
    OT_KEY_SCREENSHOT_PORTABLE,
    OT_COUNT
} OverlayText;

static const char *const ov_en[OT_COUNT] = {
    [OT_SETTINGS] = "Settings",
    [OT_PATCHES] = "Patches",
    [OT_KEYS] = "Keys & mouse",
    [OT_CLOSE] = "Close",
    [OT_ON] = "On",
    [OT_OFF] = "Off",
    [OT_FULLSCREEN] = "Fullscreen",
    [OT_DYNAMIC_RES] = "Dynamic resolution",
    [OT_UI_SCALE] = "UI scale",
    [OT_MAP_SCALE] = "Map scale",
    [OT_SCALE_AUTO] = "Auto",
    [OT_SCALE_MATCH_UI] = "Match UI",
    [OT_SCALING] = "Scaling",
    [OT_SHARP] = "Sharp pixels",
    [OT_SMOOTH] = "Smooth",
    [OT_MUSIC] = "Music (after a restart)",
    [OT_MUSIC_AUTO] = "Automatic",
    [OT_MUSIC_FM] = "FM",
    [OT_MUSIC_GM] = "General MIDI",
    [OT_MUSIC_DS] = "Settlers DS",
    [OT_DISCORD] = "Discord status",
    [OT_SHOW_FPS] = "Show frame rate",
    [OT_LIVE_SIZE] = "UI %dx%d  (window %dx%d)",
    [OT_GROUP_COMFORT] = "Comfort",
    [OT_GROUP_GAME] = "Game",
    [OT_GROUP_FIX] = "Fixes",
    [OT_GROUP_CHEAT] = "Cheats",
    [OT_CAMERA_KEYS] = "Move the map with keys",
    [OT_CAMERA_SPEED] = "Key scrolling speed: %s",
    [OT_SLOW] = "Slow",
    [OT_NORMAL] = "Normal",
    [OT_FAST] = "Fast",
    [OT_MIDDLE_DRAG] = "Middle button drags the map",
    [OT_DRAG_BOARD] = "Right button grabs the map",
    [OT_DRAG_BOARD_TOUCH] = "Finger grabs the map",
    [OT_WHEEL_ZOOM] = "Wheel zoom",
    [OT_WHEEL_ZOOM_TOUCH] = "Zoom with two fingers",
    [OT_POINTER_STAYS] = "Activity window: pointer stays put",
    [OT_ACTIVITY_FOCUS] = "Activity window: autofocus",
    [OT_SMOOTH_SCROLL] = "Smooth scrolling",
    [OT_SMOOTH_FIGURES] = "Figures walk smoothly",
    [OT_DISPLAY_PACE] = "Frame rate of the display",
    [OT_MAX_FPS] = "At most: %s",
    [OT_FPS_DISPLAY] = "as the display",
    [OT_SPEED] = "Game speed up to 4x (V)",
    [OT_SPEED_TOUCH] = "Game speed up to 4x",
    [OT_SPEED_START] = "Speed at start: %dx",
    [OT_MUSIC_SHUFFLE] = "Shuffle the music",
    [OT_SHUFFLE_ROUNDS] = "Plays per song: %d",
    [OT_SEAFARING] = "Seafaring in free games",
    [OT_HARBOUR_SITES] = "Generate harbour sites",
    [OT_SHIP_FIXES] = "Fix the ship transport",
    [OT_FIX_SHARE] = "No empty ship trips",
    [OT_FIX_WANT] = "No harbour wants left standing",
    [OT_FIX_ANCHOR] = "No crash when a harbour falls",
    [OT_ALL_CHAPTERS] = "Roman campaign: all chapters open",
    [OT_ALL_LANDS] = "World campaign: all lands open",
    [OT_RISK_TITLE] = "Turn on a game patch?",
    [OT_RISK_TEXT] = "This patch changes how the game plays and takes effect at once, "
                     "in the running game and in loaded ones. Games started without it "
                     "may run into errors. Save first if the game matters to you.",
    [OT_RISK_CONFIRM] = "Turn on",
    [OT_RISK_CANCEL] = "Cancel",
    [OT_KEY_SPEED] = "V: game speed 1x, 2x, 4x",
    [OT_KEY_ARROWS] = "Arrow keys, W A S D: move the map",
    [OT_KEY_BUILDING_STATUS] = "X: toggle building status",
    [OT_KEY_MIDDLE] = "Drag with the middle button: move the map",
    [OT_KEY_RIGHT] = "Drag with the right button: grab the map or move the camera",
    [OT_KEY_WHEEL] = "Mouse wheel: zoom the map in and out",
    [OT_KEY_FULLSCREEN] = "Alt+Enter: fullscreen on and off",
    [OT_KEY_OPTIONS] = "Alt+O: ReSettlered II options",
    [OT_KEY_SCREENSHOT] = "Print Screen: screenshot to Pictures/ReSettlered2",
    [OT_KEY_SCREENSHOT_PORTABLE] = "Print Screen: screenshot to portable/screenshots",
};

static const char *const ov_de[OT_COUNT] = {
    [OT_SETTINGS] = "Einstellungen",
    [OT_PATCHES] = "Patches",
    [OT_KEYS] = "Tasten",
    [OT_CLOSE] = "Schließen",
    [OT_ON] = "An",
    [OT_OFF] = "Aus",
    [OT_FULLSCREEN] = "Vollbild",
    [OT_DYNAMIC_RES] = "Dynamische Auflösung",
    [OT_UI_SCALE] = "Oberfläche",
    [OT_MAP_SCALE] = "Kartengröße",
    [OT_SCALE_AUTO] = "Automatisch",
    [OT_SCALE_MATCH_UI] = "wie Oberfläche",
    [OT_SCALING] = "Skalierung",
    [OT_SHARP] = "Scharfe Pixel",
    [OT_SMOOTH] = "Weich",
    [OT_MUSIC] = "Musik (ab Neustart)",
    [OT_MUSIC_AUTO] = "Automatisch",
    [OT_MUSIC_DS] = "Siedler DS",
    [OT_DISCORD] = "Discord-Status",
    [OT_SHOW_FPS] = "Bildrate anzeigen",
    [OT_LIVE_SIZE] = "Oberfläche %dx%d  (Fenster %dx%d)",
    [OT_GROUP_COMFORT] = "Komfort",
    [OT_GROUP_GAME] = "Spiel",
    [OT_GROUP_FIX] = "Fehlerbehebungen",
    [OT_GROUP_CHEAT] = "Cheats",
    [OT_CAMERA_KEYS] = "Karte mit Tasten bewegen",
    [OT_CAMERA_SPEED] = "Tempo der Tasten: %s",
    [OT_SLOW] = "Langsam",
    [OT_NORMAL] = "Normal",
    [OT_FAST] = "Schnell",
    [OT_MIDDLE_DRAG] = "Mittlere Maustaste zieht Karte",
    [OT_DRAG_BOARD] = "Rechte Maustaste greift Karte",
    [OT_DRAG_BOARD_TOUCH] = "Finger greift Karte",
    [OT_WHEEL_ZOOM] = "Mausrad-Zoom",
    [OT_WHEEL_ZOOM_TOUCH] = "Zoom mit zwei Fingern",
    [OT_POINTER_STAYS] = "Aktionsfenster: Zeiger bleibt stehen",
    [OT_ACTIVITY_FOCUS] = "Aktionsfenster: Autofokus",
    [OT_SMOOTH_SCROLL] = "Weiches Scrollen",
    [OT_SMOOTH_FIGURES] = "Figuren laufen flüssig",
    [OT_DISPLAY_PACE] = "Bildrate wie der Bildschirm",
    [OT_MAX_FPS] = "Höchstens: %s",
    [OT_FPS_DISPLAY] = "wie der Bildschirm",
    [OT_SPEED] = "Spieltempo bis 4x (V)",
    [OT_SPEED_TOUCH] = "Spieltempo bis 4x",
    [OT_SPEED_START] = "Tempo beim Start: %dx",
    [OT_MUSIC_SHUFFLE] = "Musik in zufälliger Folge",
    [OT_SHUFFLE_ROUNDS] = "Durchläufe je Stück: %d",
    [OT_SEAFARING] = "Seefahrt im freien Spiel",
    [OT_HARBOUR_SITES] = "Hafenplätze erzeugen",
    [OT_SHIP_FIXES] = "Seefahrt-Fehler beheben",
    [OT_FIX_SHARE] = "Keine leeren Schiffsfahrten",
    [OT_FIX_WANT] = "Kein hängender Hafenbedarf",
    [OT_FIX_ANCHOR] = "Kein Absturz bei verlorenem Hafen",
    [OT_ALL_CHAPTERS] = "Römische Kampagne: alle Kapitel frei",
    [OT_ALL_LANDS] = "Welt-Kampagne: alle Länder frei",
    [OT_RISK_TITLE] = "Spiel-Patch einschalten?",
    [OT_RISK_TEXT] = "Dieser Patch ändert, wie das Spiel abläuft. Er wirkt sofort, "
                     "im laufenden Spiel und in geladenen Spielständen. Bei Spielen, "
                     "die ohne ihn begonnen wurden, kann es zu Fehlern kommen. "
                     "Speichern Sie vorher, wenn Ihnen das Spiel wichtig ist.",
    [OT_RISK_CONFIRM] = "Einschalten",
    [OT_RISK_CANCEL] = "Abbrechen",
    [OT_KEY_SPEED] = "V: Spieltempo 1x, 2x, 4x",
    [OT_KEY_ARROWS] = "Pfeiltasten, W A S D: Karte bewegen",
    [OT_KEY_BUILDING_STATUS] = "X: Gebäudestatus ein- und ausblenden",
    [OT_KEY_MIDDLE] = "Mittlere Maustaste ziehen: Karte bewegen",
    [OT_KEY_RIGHT] = "Rechte Maustaste ziehen: Karte greifen oder Kamera fahren",
    [OT_KEY_WHEEL] = "Mausrad: Karte vergrößern und verkleinern",
    [OT_KEY_FULLSCREEN] = "Alt+Enter: Vollbild an und aus",
    [OT_KEY_OPTIONS] = "Alt+O: ReSettlered II Einstellungen",
    [OT_KEY_SCREENSHOT] = "Druck: Bildschirmfoto in Bilder/ReSettlered2",
    [OT_KEY_SCREENSHOT_PORTABLE] = "Druck: Bildschirmfoto in portable/screenshots",
};

static const char *const ov_it[OT_COUNT] = {
    [OT_SETTINGS] = "Impostazioni",
    [OT_PATCHES] = "Patch",
    [OT_KEYS] = "Tasti e mouse",
    [OT_CLOSE] = "Chiudi",
    [OT_ON] = "Attivo",
    [OT_OFF] = "Disattivo",
    [OT_FULLSCREEN] = "Schermo intero",
    [OT_DYNAMIC_RES] = "Risoluzione dinamica",
    [OT_UI_SCALE] = "Interfaccia",
    [OT_MAP_SCALE] = "Scala mappa",
    [OT_SCALE_AUTO] = "Automatica",
    [OT_SCALE_MATCH_UI] = "come l'interfaccia",
    [OT_SCALING] = "Scalatura",
    [OT_SHARP] = "Pixel nitidi",
    [OT_SMOOTH] = "Morbido",
    [OT_MUSIC] = "Musica (al riavvio)",
    [OT_MUSIC_AUTO] = "Automatica",
    [OT_MUSIC_FM] = "FM",
    [OT_MUSIC_GM] = "General MIDI",
    [OT_MUSIC_DS] = "Settlers DS",
    [OT_DISCORD] = "Stato Discord",
    [OT_SHOW_FPS] = "Mostra frequenza fotogrammi",
    [OT_LIVE_SIZE] = "Interfaccia %dx%d  (finestra %dx%d)",
    [OT_GROUP_COMFORT] = "Comodità",
    [OT_GROUP_GAME] = "Gioco",
    [OT_GROUP_FIX] = "Correzioni",
    [OT_GROUP_CHEAT] = "Trucchi",
    [OT_CAMERA_KEYS] = "Sposta la mappa con i tasti",
    [OT_CAMERA_SPEED] = "Velocità dei tasti: %s",
    [OT_SLOW] = "Lenta",
    [OT_NORMAL] = "Normale",
    [OT_FAST] = "Rapida",
    [OT_MIDDLE_DRAG] = "Il tasto centrale trascina la mappa",
    [OT_DRAG_BOARD] = "Il tasto destro afferra la mappa",
    [OT_DRAG_BOARD_TOUCH] = "Il dito afferra la mappa",
    [OT_WHEEL_ZOOM] = "Zoom con la rotella",
    [OT_WHEEL_ZOOM_TOUCH] = "Zoom con due dita",
    [OT_POINTER_STAYS] = "Finestra attività: il puntatore resta fermo",
    [OT_ACTIVITY_FOCUS] = "Finestra attività: focus automatico",
    [OT_SMOOTH_SCROLL] = "Scorrimento fluido",
    [OT_SMOOTH_FIGURES] = "Figure animate in modo fluido",
    [OT_DISPLAY_PACE] = "Frequenza fotogrammi del display",
    [OT_MAX_FPS] = "Al massimo: %s",
    [OT_FPS_DISPLAY] = "come il display",
    [OT_SPEED] = "Velocità di gioco fino a 4x (V)",
    [OT_SPEED_TOUCH] = "Velocità di gioco fino a 4x",
    [OT_SPEED_START] = "Velocità iniziale: %dx",
    [OT_MUSIC_SHUFFLE] = "Musica in ordine casuale",
    [OT_SHUFFLE_ROUNDS] = "Riproduzioni per brano: %d",
    [OT_SEAFARING] = "Navigazione nel gioco libero",
    [OT_HARBOUR_SITES] = "Genera punti porto",
    [OT_SHIP_FIXES] = "Correggi il trasporto navale",
    [OT_FIX_SHARE] = "Nessun viaggio a vuoto",
    [OT_FIX_WANT] = "Nessuna richiesta di porto in sospeso",
    [OT_FIX_ANCHOR] = "Nessun crash quando un porto cade",
    [OT_ALL_CHAPTERS] = "Campagna romana: tutti i capitoli aperti",
    [OT_ALL_LANDS] = "Campagna mondiale: tutte le terre aperte",
    [OT_RISK_TITLE] = "Attivare una patch del gioco?",
    [OT_RISK_TEXT] = "Questa patch cambia il funzionamento del gioco. Ha effetto subito, "
                     "nel gioco in corso e nei salvataggi che carica. I giochi iniziati "
                     "senza potrebbero dare errori; salvi prima se il gioco Le importa.",
    [OT_RISK_CONFIRM] = "Attiva",
    [OT_RISK_CANCEL] = "Annulla",
    [OT_KEY_SPEED] = "V: velocità 1x, 2x, 4x",
    [OT_KEY_ARROWS] = "Frecce, W A S D: sposta la mappa",
    [OT_KEY_BUILDING_STATUS] = "X: mostra e nascondi lo stato degli edifici",
    [OT_KEY_MIDDLE] = "Tasto centrale: sposta la mappa",
    [OT_KEY_RIGHT] = "Tasto destro: afferra la mappa o muovi la camera",
    [OT_KEY_WHEEL] = "Rotella: ingrandisci e riduci la mappa",
    [OT_KEY_FULLSCREEN] = "Alt+Enter: schermo intero",
    [OT_KEY_OPTIONS] = "Alt+O: opzioni di ReSettlered II",
    [OT_KEY_SCREENSHOT] = "Stamp: screenshot in Immagini/ReSettlered2",
    [OT_KEY_SCREENSHOT_PORTABLE] = "Stamp: screenshot in portable/screenshots",
};

static SDL_Window *ov_window;
static SDL_Renderer *ov_renderer;
static bool ov_open;
static OverlayTab tab = OV_TAB_SETTINGS;
static int confirm_patch = -1;
static UiScroll settings_scroll, patches_scroll, keys_scroll;

static SDL_AtomicInt want_open;
static SDL_AtomicInt change_bits;

static SDL_Mutex *tile_lock;
static uint32_t *tile_argb;
static int tile_w, tile_h;
static bool tile_dirty;

static const char *tr_ov(OverlayText id)
{
    static const char *const *const tables[LANG_COUNT] = {
        [LANG_EN] = ov_en, [LANG_DE] = ov_de, [LANG_IT] = ov_it,
    };
    const char *const *table = tables[language_now()];
    return table && table[id] ? table[id] : ov_en[id];
}

void platform_open_options(void)
{
    SDL_SetAtomicInt(&want_open, 1);
}

void platform_notify_change(uint32_t bits)
{
    for (;;) {
        int cur = SDL_GetAtomicInt(&change_bits);
        int next = cur | (int)bits;
        if (SDL_CompareAndSwapAtomicInt(&change_bits, cur, next))
            break;
    }
}

uint32_t platform_take_changes(void)
{
    for (;;) {
        int cur = SDL_GetAtomicInt(&change_bits);
        if (!cur)
            return 0;
        if (SDL_CompareAndSwapAtomicInt(&change_bits, cur, 0))
            return (uint32_t)cur;
    }
}

void overlay_init(SDL_Window *w, SDL_Renderer *r)
{
    ov_window = w;
    ov_renderer = r;
    if (!tile_lock)
        tile_lock = SDL_CreateMutex();
}

void overlay_set_panel_tile(const uint32_t *argb, int w, int h)
{
    if (!argb || w <= 0 || h <= 0 || w > 256 || h > 256)
        return;
    if (!tile_lock)
        tile_lock = SDL_CreateMutex();
    size_t bytes = (size_t)w * (size_t)h * sizeof *argb;
    uint32_t *copy = malloc(bytes);
    if (!copy)
        return;
    memcpy(copy, argb, bytes);
    SDL_LockMutex(tile_lock);
    free(tile_argb);
    tile_argb = copy;
    tile_w = w;
    tile_h = h;
    tile_dirty = true;
    SDL_UnlockMutex(tile_lock);
}

static void ensure_attached(void)
{
    if (!ui_attached() && ov_window && ov_renderer)
        ui_attach(ov_window, ov_renderer);
}

static void set_open(bool on)
{
    if (on == ov_open)
        return;
    ov_open = on;
    confirm_patch = -1;
    if (on) {
        ensure_attached();
        ui_reset_input();
        if (ov_window)
            SDL_ShowCursor();
    } else {
        if (ui_attached())
            ui_reset_input();
        if (ov_window)
            SDL_HideCursor();
    }
}

bool overlay_is_open(void)
{
    if (SDL_CompareAndSwapAtomicInt(&want_open, 1, 0))
        set_open(true);
    return ov_open;
}

void overlay_toggle(void)
{
    SDL_SetAtomicInt(&want_open, 0);
    set_open(!ov_open);
}

void overlay_close(void)
{
    SDL_SetAtomicInt(&want_open, 0);
    set_open(false);
}

bool overlay_event(SDL_Event *e)
{
    if (e->type == SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED ||
        e->type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED ||
        e->type == SDL_EVENT_WINDOW_RESIZED) {
        if (ui_attached())
            ui_event(e);
        return false;
    }
    if (!overlay_is_open())
        return false;
    if (e->type == SDL_EVENT_QUIT)
        return false;
    /* Keep Alt+Enter (fullscreen) and Alt+O (toggle overlay) working */
    if (e->type == SDL_EVENT_KEY_DOWN && !e->key.repeat && (e->key.mod & SDL_KMOD_ALT)) {
        if (e->key.scancode == SDL_SCANCODE_O) {
            set_open(false);
            return true;
        }
        if (e->key.scancode == SDL_SCANCODE_RETURN && ov_window) {
            bool fs = (SDL_GetWindowFlags(ov_window) & SDL_WINDOW_FULLSCREEN) != 0;
            platform_set_fullscreen(!fs);
            return true;
        }
    }
    if (e->type == SDL_EVENT_KEY_DOWN || e->type == SDL_EVENT_KEY_UP ||
        e->type == SDL_EVENT_MOUSE_MOTION || e->type == SDL_EVENT_MOUSE_BUTTON_DOWN ||
        e->type == SDL_EVENT_MOUSE_BUTTON_UP || e->type == SDL_EVENT_MOUSE_WHEEL ||
        e->type == SDL_EVENT_WINDOW_MOUSE_LEAVE) {
        ui_event(e);
        return true;
    }
    return false;
}

/* ---- Settings tab ---- */

static const int ui_scale_vals[] = {0, 100, 125, 150, 175, 200, 250, 300};
static const int map_scale_vals[] = {0, 75, 100, 125, 150, 175, 200, 250, 300};

static int next_in(const int *vals, int count, int cur)
{
    for (int i = 0; i < count; i++)
        if (vals[i] == cur)
            return vals[(i + 1) % count];
    return vals[0];
}

static void draw_settings_tab(float x, float y, float w, float h)
{
    bool compact = ui_compact();
    float bh = compact ? 36.f : 32.f;
    float step = bh + 6.f;
#ifdef __ANDROID__
    int nrows = 6;
#else
    int nrows = 8;
#endif
    float content_h = nrows * step + 4.f;
    ui_scroll_begin(&settings_scroll, x, y, w, h, content_h);
    float bw = content_h > h ? w - (compact ? 26.f : 20.f) : w;
    float cy = y - settings_scroll.offset;
    char label[160];

#ifndef __ANDROID__
    int fs = settings_get("fullscreen", 0);
    snprintf(label, sizeof label, "%s: %s", tr_ov(OT_FULLSCREEN), tr_ov(fs ? OT_ON : OT_OFF));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN))
        platform_set_fullscreen(!fs);
    cy += step;
#endif

    int dyn = settings_get("dynamic_res", video_dynamic_default);
    snprintf(label, sizeof label, "%s: %s", tr_ov(OT_DYNAMIC_RES), tr_ov(dyn ? OT_ON : OT_OFF));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN)) {
        opt_res = false;
        settings_set("dynamic_res", !dyn);
        platform_notify_change(PLATFORM_CHANGE_DYNAMIC_RES);
    }
    cy += step;

    int uis = opt_ui_scale ? opt_ui_scale : settings_get("ui_scale", 0);
    if (uis > 0)
        snprintf(label, sizeof label, "%s: %d%%", tr_ov(OT_UI_SCALE), uis);
    else
        snprintf(label, sizeof label, "%s: %s", tr_ov(OT_UI_SCALE), tr_ov(OT_SCALE_AUTO));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN)) {
        int next = next_in(ui_scale_vals, (int)(sizeof ui_scale_vals / sizeof ui_scale_vals[0]), uis);
        opt_ui_scale = 0;
        settings_set("ui_scale", next);
        platform_notify_change(PLATFORM_CHANGE_UI_SCALE);
    }
    cy += step;

    int ms = opt_map_scale ? opt_map_scale : settings_get("map_scale", 0);
    if (ms > 0)
        snprintf(label, sizeof label, "%s: %d%%", tr_ov(OT_MAP_SCALE), ms);
    else
        snprintf(label, sizeof label, "%s: %s", tr_ov(OT_MAP_SCALE), tr_ov(OT_SCALE_MATCH_UI));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN)) {
        int next = next_in(map_scale_vals, (int)(sizeof map_scale_vals / sizeof map_scale_vals[0]), ms);
        opt_map_scale = 0;
        settings_set("map_scale", next);
    }
    cy += step;

    int smooth = settings_get("smooth", 0);
    snprintf(label, sizeof label, "%s: %s", tr_ov(OT_SCALING), tr_ov(smooth ? OT_SMOOTH : OT_SHARP));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN))
        platform_set_smooth(!smooth);
    cy += step;

    int fps = settings_get("show_fps", 0);
    snprintf(label, sizeof label, "%s: %s", tr_ov(OT_SHOW_FPS), tr_ov(fps ? OT_ON : OT_OFF));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN))
        settings_set("show_fps", !fps);
    cy += step;

#ifndef __ANDROID__
    int disc = settings_get("discord", 1);
    snprintf(label, sizeof label, "%s: %s", tr_ov(OT_DISCORD), tr_ov(disc ? OT_ON : OT_OFF));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN)) {
        settings_set("discord", !disc);
        platform_notify_change(PLATFORM_CHANGE_DISCORD);
    }
    cy += step;
#endif

    static const OverlayText music_names[] = {
        OT_MUSIC_AUTO, OT_MUSIC_FM, OT_MUSIC_GM, OT_OFF, OT_MUSIC_DS
    };
    static const int next_with_ds[] = {MUSIC_FM, MUSIC_GM, MUSIC_DS, MUSIC_AUTO, MUSIC_OFF};
    bool ds_music = dsmusic_imported();
    int m = settings_get("music", MUSIC_AUTO);
    if (m < MUSIC_AUTO || m > MUSIC_DS || (m == MUSIC_DS && !ds_music))
        m = MUSIC_AUTO;
    snprintf(label, sizeof label, "%s: %s", tr_ov(OT_MUSIC), tr_ov(music_names[m]));
    if (ui_button(x, cy, bw, bh, label, BUTTON_GREEN))
        settings_set("music", ds_music ? next_with_ds[m] : (m + 1) % 4);

    ui_scroll_end();
}

/* ---- Patches tab ---- */

static OverlayText patch_text_id(int id)
{
    static const OverlayText names[P_COUNT] = {
        [P_CAMERA_KEYS] = OT_CAMERA_KEYS,
        [P_CAMERA_SPEED] = OT_CAMERA_SPEED,
        [P_MIDDLE_DRAG] = OT_MIDDLE_DRAG,
        [P_DRAG_BOARD] = OT_DRAG_BOARD,
        [P_WHEEL_ZOOM] = OT_WHEEL_ZOOM,
        [P_POINTER_STAYS] = OT_POINTER_STAYS,
        [P_ACTIVITY_FOCUS] = OT_ACTIVITY_FOCUS,
        [P_SMOOTH_SCROLL] = OT_SMOOTH_SCROLL,
        [P_SMOOTH_FIGURES] = OT_SMOOTH_FIGURES,
        [P_DISPLAY_PACE] = OT_DISPLAY_PACE,
        [P_MAX_FPS] = OT_MAX_FPS,
        [P_SPEED] = OT_SPEED,
        [P_SPEED_START] = OT_SPEED_START,
        [P_MUSIC_SHUFFLE] = OT_MUSIC_SHUFFLE,
        [P_SHUFFLE_ROUNDS] = OT_SHUFFLE_ROUNDS,
        [P_SEAFARING] = OT_SEAFARING,
        [P_HARBOUR_SITES] = OT_HARBOUR_SITES,
        [P_SHIP_FIXES] = OT_SHIP_FIXES,
        [P_FIX_SHARE] = OT_FIX_SHARE,
        [P_FIX_WANT] = OT_FIX_WANT,
        [P_FIX_ANCHOR] = OT_FIX_ANCHOR,
        [P_ALL_CHAPTERS] = OT_ALL_CHAPTERS,
        [P_ALL_LANDS] = OT_ALL_LANDS,
    };
#ifdef __ANDROID__
    if (id == P_DRAG_BOARD)
        return OT_DRAG_BOARD_TOUCH;
    if (id == P_WHEEL_ZOOM)
        return OT_WHEEL_ZOOM_TOUCH;
    if (id == P_SPEED)
        return OT_SPEED_TOUCH;
#endif
    return names[id];
}

static void patch_val_label(int id, char *out, size_t size)
{
    int v = patch_get((PatchId)id);
    if (id == P_CAMERA_SPEED) {
        static const OverlayText speeds[] = {OT_SLOW, OT_NORMAL, OT_FAST};
        snprintf(out, size, tr_ov(OT_CAMERA_SPEED), tr_ov(speeds[v >= 1 && v <= 3 ? v - 1 : 1]));
    } else if (id == P_MAX_FPS) {
        char n[16];
        snprintf(n, sizeof n, "%d", v);
        snprintf(out, size, tr_ov(OT_MAX_FPS), v > 0 ? n : tr_ov(OT_FPS_DISPLAY));
    } else {
        snprintf(out, size, tr_ov(patch_text_id(id)), v);
    }
}

static void notify_patch(int id)
{
    if (id == P_SPEED || id == P_SPEED_START)
        platform_notify_change(PLATFORM_CHANGE_SPEED);
}

static void draw_patches_tab(float x, float y, float w, float h)
{
    static const OverlayText group_titles[] = {
        [PATCH_COMFORT] = OT_GROUP_COMFORT,
        [PATCH_GAME] = OT_GROUP_GAME,
        [PATCH_FIX] = OT_GROUP_FIX,
        [PATCH_CHEAT] = OT_GROUP_CHEAT,
    };
    bool compact = ui_compact();
    const float indent = 28.f;
    const float row = compact ? 40.f : 31.f;
    const float head = compact ? 32.f : 28.f;
    float content_h = 8.f;
    for (int g = PATCH_COMFORT; g <= PATCH_CHEAT; g++) {
        int n = 0;
        for (int id = 0; id < P_COUNT; id++)
            n += patch_defs[id].group == (PatchGroup)g && PATCH_ON_THIS_DEVICE(id);
        if (n)
            content_h += head + n * row + 8.f;
    }
    ui_scroll_begin(&patches_scroll, x, y, w, h, content_h);
    float col_w = w - (compact ? 28.f : 22.f);
    float cy = y + 2.f - patches_scroll.offset;
    for (int g = PATCH_COMFORT; g <= PATCH_CHEAT; g++) {
        bool any = false;
        for (int id = 0; id < P_COUNT; id++)
            any |= patch_defs[id].group == (PatchGroup)g && PATCH_ON_THIS_DEVICE(id);
        if (!any)
            continue;
        ui_gold(FONT_BODY, x, cy, tr_ov(group_titles[g]));
        cy += head;
        for (int id = 0; id < P_COUNT; id++) {
            const PatchDef *d = &patch_defs[id];
            if (d->group != (PatchGroup)g || !PATCH_ON_THIS_DEVICE(id))
                continue;
            bool sub = d->parent != PATCH_NO_PARENT;
            float ex = x + (sub ? indent : 0.f);
            float ew = col_w - (sub ? indent : 0.f);
            ui_disabled(sub && !patch_on((PatchId)d->parent));
            if (d->count) {
                char label[120];
                patch_val_label(id, label, sizeof label);
                float bh = compact ? 32.f : 26.f;
                if (ui_button(ex, cy - (bh - 20.f) / 2.f, SDL_min(ew, 340.f), bh, label, BUTTON_GREEN)) {
                    int i = 0;
                    while (i < d->count && d->values[i] != patch_get((PatchId)id))
                        i++;
                    settings_set(d->key, d->values[(i + 1) % d->count]);
                    notify_patch(id);
                }
            } else {
                bool on = patch_get((PatchId)id) != 0;
                if (ui_checkbox(ex, cy, ew, tr_ov(patch_text_id(id)), &on)) {
                    if (on && patch_asks((PatchId)id)) {
                        confirm_patch = id;
                        ui_drop_keys();
                    } else {
                        settings_set(d->key, on);
                        notify_patch(id);
                    }
                }
            }
            ui_disabled(false);
            cy += row;
        }
        cy += 8.f;
    }
    ui_scroll_end();
}

/* ---- Keys tab ---- */

static void draw_keys_tab(float x, float y, float w, float h)
{
    static const OverlayText lines[] = {
        OT_KEY_SPEED, OT_KEY_ARROWS, OT_KEY_BUILDING_STATUS, OT_KEY_MIDDLE,
        OT_KEY_RIGHT, OT_KEY_WHEEL, OT_KEY_FULLSCREEN, OT_KEY_OPTIONS, OT_KEY_SCREENSHOT,
    };
    int n = (int)(sizeof lines / sizeof lines[0]);
    float lh = ui_line_height(FONT_BODY) + 12.f;
    float content_h = n * lh + 8.f;
    ui_scroll_begin(&keys_scroll, x, y, w, h, content_h);
    float tw = content_h > h ? w - 22.f : w;
    float cy = y + 4.f - keys_scroll.offset;
    for (int i = 0; i < n; i++) {
        OverlayText t = lines[i];
        if (t == OT_KEY_SCREENSHOT && user_portable())
            t = OT_KEY_SCREENSHOT_PORTABLE;
        cy += ui_paragraph(FONT_BODY, x, cy, tw, UI_TEXT, tr_ov(t)) + 10.f;
    }
    ui_scroll_end();
}

static void draw_confirm_modal(void)
{
    ui_dim();
    ui_block(false);
    bool compact = ui_compact();
    float pw = compact ? ui_width() : UI_W;
    float ph = compact ? ui_height() : UI_H;
    float w = compact ? SDL_min(pw - 64.f, 560.f) : 500.f;
    float bh = compact ? 38.f : 32.f;
    float h = 116.f + bh + ui_paragraph_height(FONT_BODY, w - 56.f, tr_ov(OT_RISK_TEXT));
    float x = (pw - w) / 2.f;
    float y0 = (ph - h) / 2.f;
    float y = ui_frame_textured(x, y0, w, h, tr_ov(OT_RISK_TITLE));
    ui_paragraph(FONT_BODY, x + 28.f, y + 6.f, w - 56.f, UI_TEXT, tr_ov(OT_RISK_TEXT));
    float by = y0 + h - 24.f - bh;
    if (ui_button(x + 28.f, by, 180.f, bh, tr_ov(OT_RISK_CANCEL), BUTTON_RED) || ui_key(SDLK_ESCAPE)) {
        confirm_patch = -1;
    } else if (ui_button(x + w - 28.f - 180.f, by, 180.f, bh, tr_ov(OT_RISK_CONFIRM), BUTTON_GREEN) ||
               ui_key(SDLK_RETURN)) {
        settings_set(patch_defs[confirm_patch].key, 1);
        notify_patch(confirm_patch);
        confirm_patch = -1;
    }
}

void overlay_draw(bool standalone)
{
    if (!overlay_is_open())
        return;
    ensure_attached();
    if (!ui_attached())
        return;
    if (tile_lock) {
        SDL_LockMutex(tile_lock);
        if (tile_dirty && tile_argb) {
            ui_panel_tile(tile_argb, tile_w, tile_h);
            tile_dirty = false;
        }
        SDL_UnlockMutex(tile_lock);
    }
    if (standalone)
        ui_overlay_begin();

    ui_dim();
    if (confirm_patch >= 0)
        ui_block(true);

    bool compact = ui_compact();
    float pw = compact ? ui_width() : UI_W;
    float ph = compact ? ui_height() : UI_H;
    float w = compact ? SDL_min(pw - 32.f, 660.f) : 600.f;
    float h = compact ? ph - 24.f : 532.f;
    float x = (pw - w) / 2.f;
    float y = (ph - h) / 2.f;

    float top = ui_frame_textured(x, y, w, h, "ReSettlered II");
    float pad = 28.f;
    float in_x = x + pad;
    float in_w = w - 2.f * pad;

    /* Tabs */
#ifdef __ANDROID__
    int ntabs = 2;
#else
    int ntabs = OV_TAB_COUNT;
#endif
    static const OverlayText tab_labels[OV_TAB_COUNT] = {OT_SETTINGS, OT_PATCHES, OT_KEYS};
    float tab_gap = 10.f;
    float tab_h = compact ? 34.f : 30.f;
    float tab_w = (in_w - (ntabs - 1) * tab_gap) / ntabs;
    float tab_y = top - 2.f;
    for (int i = 0; i < ntabs; i++) {
        float tx = in_x + i * (tab_w + tab_gap);
        if (ui_button(tx, tab_y, tab_w, tab_h, tr_ov(tab_labels[i]), BUTTON_GREEN))
            tab = (OverlayTab)i;
        if ((int)tab == i)
            ui_progress(tx + 8.f, tab_y + tab_h + 3.f, tab_w - 16.f, 8.f, 1.0f);
    }

    float close_h = compact ? 36.f : 32.f;
    float close_w = compact ? 170.f : 160.f;
    float footer_y = y + h - 22.f - close_h;
    float content_y = tab_y + tab_h + 18.f;
    float content_h = footer_y - 12.f - content_y;

    if (tab == OV_TAB_SETTINGS)
        draw_settings_tab(in_x, content_y, in_w, content_h);
    else if (tab == OV_TAB_PATCHES)
        draw_patches_tab(in_x, content_y, in_w, content_h);
    else
        draw_keys_tab(in_x, content_y, in_w, content_h);

    /* Footer: live resolution hint on the left, Close button on the right */
    if (tab == OV_TAB_SETTINGS) {
        int ow = 0, oh = 0;
        platform_output_size(&ow, &oh);
        int vw = video_width(), vh = video_height();
        if (vw > 0 && vh > 0 && ow > 0 && oh > 0) {
            char info[96];
            snprintf(info, sizeof info, tr_ov(OT_LIVE_SIZE), vw, vh, ow, oh);
            ui_text(FONT_SMALL, in_x, footer_y + (close_h - ui_line_height(FONT_SMALL)) / 2.f, UI_TEXT, info);
        }
    }

    bool close_hit = ui_button(in_x + in_w - close_w, footer_y, close_w, close_h, tr_ov(OT_CLOSE), BUTTON_RED);
    if (confirm_patch < 0 && (close_hit || ui_key(SDLK_ESCAPE) || ui_clicked_outside(x, y, w, h)))
        set_open(false);

    if (confirm_patch >= 0)
        draw_confirm_modal();

    if (standalone)
        ui_overlay_end();
}
