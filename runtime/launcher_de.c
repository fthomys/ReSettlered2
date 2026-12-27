/* German texts of the launcher window (launcher.h). */
#include "launcher.h"

const char *const launcher_de[T_COUNT] = {
    [T_SUBTITLE] = "für Die Siedler II Gold Edition",
    [T_QUIT] = "Beenden",
    [T_BACK] = "Zurück",
    [T_OK] = "OK",
    [T_ERROR] = "Fehler",
    [T_WELCOME_TITLE] = "Willkommen",
    [T_WELCOME_TEXT] = "Mit ReSettlered II spielst du Die Siedler II Gold Edition als "
        "natives Programm, ohne DOSBox. Das Spiel ist nicht enthalten. Du brauchst deine "
        "eigene Kopie: die Gold Edition 1.51 von GOG auf Deutsch, Französisch, Polnisch "
        "oder Englisch (US).",
    [T_WELCOME_COPY] = "Wähle den Ordner, in dem Die Siedler II installiert ist "
        "(mit der S2.EXE darin). Die Spieldateien werden in den Datenordner von "
        "ReSettlered II kopiert, der Ordner wird danach nicht mehr gebraucht.",
    [T_WELCOME_COPY_APP] = "Wähle den Ordner, in dem Die Siedler II installiert ist (mit der "
        "S2.EXE darin). Die Spieldateien werden in die App kopiert, der Ordner wird danach nicht "
        "mehr gebraucht.",
    [T_COMFORT_PATCHES] = "Komfort-Patches einschalten",
    [T_COMFORT_HINT] = "Karte mit Tasten bewegen, mit der mittleren oder rechten "
        "Maustaste greifen, mit dem Mausrad zoomen, Spieltempo bis 4x.",
    [T_COMFORT_HINT_TOUCH] = "Karte mit dem Finger greifen, mit zwei Fingern zoomen, "
        "Spieltempo bis 4x.",
    [T_GAME_PATCHES] = "Spiel-Patches einschalten",
    [T_GAME_HINT] = "Seefahrt im freien Spiel, mit Hafenplätzen für Karten, die keine "
        "haben, und Fehlerbehebungen der Schifffahrt. Jeden Patch kannst du später "
        "unter Patches einzeln schalten.",
    [T_CHOOSE_FOLDER] = "Spielordner wählen…",
    [T_COPY_TITLE] = "Die Spieldateien werden kopiert",
    [T_COPY_FROM] = "aus %s",
    [T_COPY_AMOUNT] = "%d von %d MB",
    [T_DS_TITLE] = "Karten von Die Siedler DS",
    [T_DS_TEXT] = "Die Siedler DS hat über hundert Karten für das freie Spiel, die es "
        "für den PC nie gab. Wähle ein Abbild deines Moduls (eine .nds-Datei), um sie "
        "zu übernehmen. Die Kartenauswahl im Spiel zeigt sie dann unter „Siedler DS“. Die "
        "Musik kommt mit, unter Einstellungen, Musik. Das geht auch später unter Karten.",
    [T_DS_CHOOSE] = "Abbild wählen…",
    [T_SKIP] = "Überspringen",
    [T_TRANSLATE_TITLE] = "Das Spiel wird übersetzt",
    [T_TRANSLATE_TEXT] = "S2.EXE wird in Code für dieses Gerät übersetzt. Das dauert "
        "ein paar Sekunden und passiert erneut, wenn sich ReSettlered II oder das Spiel "
        "ändert.",
    [T_GCC_TITLE] = "Das Spiel wird kompiliert",
    [T_GCC_TEXT] = "Der Compiler kompiliert das übersetzte Spiel zu schnellerem Code: Datei %d von %d.",
    [T_GCC_FAILED] = "Der schnellere Code ließ sich nicht bauen. Das Spiel läuft, nur langsamer.",
    [T_PLAY] = "Spielen",
    [T_MAPS] = "Karten",
    [T_SETTINGS] = "Einstellungen",
    [T_TOOLS] = "Werkzeuge",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, deutsch",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, englisch, französisch oder polnisch",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 von GOG",
    [T_GAME_COPIED] = "Das Spiel ist kopiert.",
    [T_MAPS_TEXT] = "Eigene Karten (.swd und .wld) erscheinen im freien Spiel unter "
        "Szenario, Eigene. Die Karten von Siedler DS bekommen dort einen "
        "eigenen Knopf.",
    [T_MAPS_COUNT] = "Eigene Karten: %d    Karten von Siedler DS: %d",
    [T_DS_IMPORT] = "Karten von Siedler DS…",
    [T_MAP_IMPORT] = "Karte importieren…",
    [T_MAPS_OPEN] = "Ordner „Eigene“ öffnen",
    [T_DS_DONE] = "%d Karten von Siedler DS übernommen.",
    [T_MAP_DONE] = "Karte übernommen als %s.",
    [T_SETTINGS_TEXT] = "Gilt ab dem nächsten Spielstart. Alle anderen Einstellungen "
        "findest du im Spiel unter Optionen.",
    [T_SET_FULLSCREEN] = "Vollbild: %s",
    [T_SET_SCALING] = "Skalierung: %s",
    [T_SET_MUSIC] = "Musik: %s",
    [T_SET_SOUNDFONT] = "SoundFont: %s",
    [T_SOUNDFONT_NONE] = "keine",
    [T_SOUNDFONT_HINT] = "General MIDI braucht eine SoundFont, FM nicht. Unter „SoundFont“ lässt "
        "sich eine laden.",
    [T_SOUNDFONT_DONE] = "SoundFont %s übernommen. Sie spielt, wenn Musik auf General MIDI steht.",
    [T_NOT_SOUNDFONT] = "Das ist keine SoundFont (.sf2).",
    [T_SF_TITLE] = "SoundFont",
    [T_SF_TEXT] = "ReSettlered II kann die SoundFont GeneralUser GS 2.0.3 von S. Christian "
        "Collins herunterladen (31 MB). Sie kostet nichts, und ihre Lizenz erlaubt den "
        "Einsatz in Programmen wie diesem; der Lizenztext wird mit gespeichert. Oder "
        "wähle eine eigene .sf2-Datei.",
    [T_SF_DOWNLOAD] = "Herunterladen",
    [T_SF_CHOOSE] = "Datei wählen…",
    [T_SF_LICENSE] = "Lizenz lesen",
    [T_SF_LOADING] = "GeneralUser GS wird heruntergeladen: %d von %d MB",
    [T_DOWNLOAD_FAILED] = "Das Herunterladen ist fehlgeschlagen.",
    [T_CANCEL] = "Abbrechen",
    [T_SET_LANGUAGE] = "Sprache: %s",
    [T_SET_PATCHES] = "Patches",
    [T_SET_FPS] = "Bildrate anzeigen: %s",
    [T_RISK_TITLE] = "Spiel-Patch einschalten?",
    [T_RISK_TEXT] = "Dieser Patch ändert, wie das Spiel abläuft. Er wirkt sofort, im "
        "laufenden Spiel und in Spielständen, die du lädst. Bei Spielen, die ohne ihn "
        "begonnen wurden, kann es zu Fehlern kommen; speichere vorher, wenn dir ein "
        "Spiel wichtig ist.",
    [T_RISK_CONFIRM] = "Einschalten",
    [T_RISK_CANCEL] = "Abbrechen",
    [T_SET_LOG] = "Log: %s",
    [T_ON] = "an",
    [T_OFF] = "aus",
    [T_SHARP] = "scharfe Pixel",
    [T_SMOOTH] = "weich",
    [T_MUSIC_AUTO] = "automatisch",
    [T_MUSIC_FM] = "FM",
    [T_MUSIC_GM] = "General MIDI",
    [T_MUSIC_DS] = "Siedler DS",
    [T_PATCHES_TEXT] = "Was keinen Haken hat, bleibt wie im Original. Im Spiel findest "
        "du dieselbe Liste unter Optionen, ReSettlered II.",
    [T_GROUP_COMFORT] = "Komfort",
    [T_GROUP_GAME] = "Spiel",
    [T_GROUP_FIX] = "Fehlerbehebungen",
    [T_GROUP_CHEAT] = "Cheats",
    [T_P_CAMERA_KEYS] = "Karte mit Tasten bewegen",
    [T_P_CAMERA_SPEED] = "Tempo der Tasten: %s",
    [T_SLOW] = "langsam",
    [T_NORMAL] = "normal",
    [T_FAST] = "schnell",
    [T_P_MIDDLE_DRAG] = "Mittlere Maustaste zieht Karte",
    [T_P_DRAG_BOARD] = "Rechte Maustaste greift Karte",
    [T_P_DRAG_BOARD_TOUCH] = "Finger greift Karte",
    [T_P_WHEEL_ZOOM] = "Mausrad-Zoom",
    [T_P_WHEEL_ZOOM_TOUCH] = "Zoom mit zwei Fingern",
    [T_P_POINTER_STAYS] = "Aktionsfenster: Zeiger bleibt stehen",
    [T_P_ACTIVITY_FOCUS] = "Aktionsfenster: Autofokus",
    [T_P_SMOOTH_SCROLL] = "Weiches Scrollen",
    [T_P_SMOOTH_FIGURES] = "Figuren laufen flüssig",
    [T_P_DISPLAY_PACE] = "Bildrate wie der Bildschirm",
    [T_P_MAX_FPS] = "Höchstens: %s",
    [T_FPS_DISPLAY] = "wie der Bildschirm",
    [T_P_SPEED] = "Spieltempo bis 4x (V)",
    [T_P_SPEED_TOUCH] = "Spieltempo bis 4x",
    [T_P_SPEED_START] = "Tempo beim Start: %dx",
    [T_P_MUSIC_SHUFFLE] = "Musik in zufälliger Folge",
    [T_P_SHUFFLE_ROUNDS] = "Durchläufe je Stück: %d",
    [T_P_SEAFARING] = "Seefahrt im freien Spiel",
    [T_P_HARBOUR_SITES] = "Hafenplätze erzeugen",
    [T_P_SHIP_FIXES] = "Seefahrt-Fehler beheben",
    [T_P_FIX_SHARE] = "Keine leeren Schiffsfahrten",
    [T_P_FIX_WANT] = "Kein hängender Hafenbedarf",
    [T_P_FIX_ANCHOR] = "Kein Absturz bei verlorenem Hafen",
    [T_P_ALL_CHAPTERS] = "Römische Kampagne: alle Kapitel frei",
    [T_P_ALL_LANDS] = "Welt-Kampagne: alle Länder frei",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DEBUG] = "ausführlich",
    [T_LOG_TRACE] = "alles",
    [T_TOOLS_TEXT] = "Hilfe, wenn etwas nicht funktioniert. Häng den Log an eine "
        "Fehlermeldung auf GitHub an.",
    [T_CHANGE_FOLDER] = "Spielordner wechseln…",
    [T_RETRANSLATE] = "Neu übersetzen",
    [T_CHECK] = "Spielkopie prüfen",
    [T_OPEN_SAVES] = "Spielstände öffnen",
    [T_OPEN_DATA] = "Datenordner öffnen",
    [T_OPEN_LOG] = "Log öffnen",
    [T_CHECK_OK] = "Die Spielkopie ist vollständig: %s.",
    [T_CHECK_BAD] = "Der Spielkopie fehlt etwas. Wähle unter Werkzeuge den Spielordner neu.",
    [T_TRANSLATED] = "S2.EXE ist neu übersetzt.",
    [T_NOT_DS] = "Das ist kein Abbild von Die Siedler DS.",
    [T_NOT_MAP] = "Das ist keine Karte von Die Siedler II.",
    [T_NOT_SAVED] = "Die Karten ließen sich nicht speichern.",
    [T_NO_EXE] = "In diesem Ordner ist keine S2.EXE.",
    [T_UNKNOWN_EXE] = "Diese S2.EXE kennt ReSettlered II nicht. Es spielt die Gold Edition 1.51 "
        "von GOG auf Deutsch, Französisch, Polnisch und Englisch (US).",
    [T_INCOMPLETE] = "Diesem Ordner fehlen Spieldateien.",
    [T_COPY_FAILED] = "Das Kopieren ist fehlgeschlagen.",
    [T_TRANSLATE_FAILED] = "Das Übersetzen von S2.EXE ist fehlgeschlagen.",
    [T_GAME_FAILED] = "Das Spiel wurde mit einem Fehler beendet:",
    [T_GAME_CRASHED] = "Das Spiel wurde unerwartet beendet (Code %d).",
    [T_GAME_NOT_STARTED] = "Das Spiel konnte nicht gestartet werden:",
    [T_SEE_LOG] = "Einzelheiten stehen im Log.",
    [T_UPDATE_AVAILABLE] = "ReSettlered II %s ist verfügbar.",
    [T_UPDATE_BUTTON] = "Aktualisieren",
    [T_UPDATE_TITLE] = "ReSettlered II wird aktualisiert",
    [T_UPDATE_TEXT] = "Version %s wird heruntergeladen und installiert. Danach startet "
        "ReSettlered II neu.",
    [T_UPDATE_FAILED] = "Das Update ist fehlgeschlagen.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stabil",
    [T_UPD_NIGHTLY] = "Nightly",
    [T_CHECK_UPDATES] = "Nach Updates suchen",
    [T_UPDATE_NONE] = "ReSettlered II ist auf dem neuesten Stand.",
    [T_UPDATE_CHECK_FAILED] = "GitHub war nicht erreichbar, die Suche nach Updates ist "
        "fehlgeschlagen. Einzelheiten stehen im Log.",
    [T_UPDATE_SELF_BUILT] = "Diese Kopie ist selbst gebaut und aktualisiert sich nicht. "
        "Die neue Version holst du mit git pull.",
    [T_UPDATE_BROWSER] = "Der Browser lädt die neue Version. Tippe die "
        "heruntergeladene Datei an, dann installiert Android sie über diese.",
    [T_PREPARED] = "Bereit zum Spielen",
    [T_LANGUAGE_TITLE] = "Sprache",
    [T_HUD_SPEED] = "Tempo",
    [T_HUD_PAUSE] = "Pause",
    [T_TURN_TITLE] = "Dreh dein Tablet",
    [T_TURN_TEXT] = "ReSettlered II spielst du im Querformat. Dreht sich der Bildschirm "
        "nicht mit, schalte in den Schnelleinstellungen das automatische Drehen ein.",
    [T_DOWNGRADE_TITLE] = "Ältere Version",
    [T_DOWNGRADE_TEXT] = "Diese Version ist älter als die zuletzt gestartete (Stand %s, "
        "diese hier %s). Das ist kein Problem: Spielstände, Einstellungen und Spieldateien "
        "bleiben, wie sie sind. Patches, die es in dieser Version noch nicht gibt, fehlen "
        "hier; Spielstände, die mit ihnen gespielt wurden, laufen ohne sie weiter.",
    [T_PROJECTS_BUTTON] = "Weitere ReSettlered-Projekte entdecken",
    [T_PROJECTS_TITLE] = "ReSettlered-Projekte",
    [T_PROJECT_S4] = "Die Siedler IV Gold Edition von GOG, auf dieselbe Weise wie ReSettlered II "
        "in ein natives Programm übersetzt.",
    [T_PROJECT_OPEN] = "Auf GitHub öffnen",
    [T_DISCORD] = "Discord beitreten",
    [T_DATA_TITLE] = "Datenordner",
    [T_DATA_TEXT] = "Spielstände, Einstellungen und Log liegen in einem Ordner, den du mit einem "
        "Dateimanager oder per USB vom Computer öffnen kannst. Dafür fragt Android einmal nach dem "
        "Zugriff auf alle Dateien. Die Spielkopie und ihre Übersetzung bleiben in der App.",
    [T_DATA_MOVE] = "Was ReSettlered II bisher gespeichert hat, wird dorthin verschoben.",
    [T_DATA_AT] = "Datenordner: %s",
    [T_DATA_LOST] = "ReSettlered II kann nicht mehr in %s schreiben. Erlaube den Zugriff erneut "
        "oder wähle einen anderen Ordner.",
    [T_DATA_USE] = "Diesen Ordner nehmen",
    [T_DATA_PICK] = "Anderer Ordner…",
    [T_DATA_APP] = "In der App behalten…",
    [T_DATA_APP_WARN] = "Spielstände, Einstellungen und Log bleiben dann in der App. Kein "
        "Dateimanager und kein Computer per USB kommt an sie heran: Du kannst deine Spielstände "
        "nicht sichern und den Log keiner Fehlermeldung anhängen. Löschst du die App-Daten oder "
        "deinstallierst die App, ohne ihre Daten zu behalten, sind sie weg. Einen Datenordner "
        "kannst du später unter Werkzeuge wählen.",
    [T_DATA_APP_USE] = "In der App behalten",
    [T_DATA_IN_APP] = "Datenordner: in der App, für Dateimanager nicht erreichbar.",
    [T_DATA_CHANGE] = "Datenordner wechseln…",
    [T_DATA_MOVING] = "Deine Daten werden verschoben…",
    [T_DATA_ACCESS] = "Ohne Zugriff auf alle Dateien kann ReSettlered II nicht außerhalb der App "
        "schreiben. Du kannst die Daten stattdessen in der App behalten.",
    [T_DATA_OCCUPIED] = "Dieser Ordner enthält andere Dateien. Wähle einen leeren Ordner oder "
        "einen, den ReSettlered II schon genutzt hat.",
    [T_DATA_REMOTE] = "Wähle einen Ordner im Speicher dieses Geräts.",
    [T_DATA_FAILED] = "Die Daten konnten nicht verschoben werden. Prüfe den freien Speicher und "
        "den Zugriff auf den Ordner.",
};
