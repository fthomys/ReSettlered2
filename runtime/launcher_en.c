/* English texts of the launcher window (launcher.h), also for every
 * system language other than German. */
#include "launcher.h"

const char *const launcher_en[T_COUNT] = {
    [T_SUBTITLE] = "for The Settlers II Gold Edition",
    [T_QUIT] = "Quit",
    [T_BACK] = "Back",
    [T_OK] = "OK",
    [T_ERROR] = "Error",
    [T_WELCOME_TITLE] = "Welcome",
    [T_WELCOME_TEXT] = "With ReSettlered II you play The Settlers II Gold Edition as a "
        "native program, without DOSBox. The game is not included. You need your own "
        "copy: GOG's Gold Edition 1.51 in German, French, Polish or English (US).",
    [T_WELCOME_COPY] = "Choose the folder The Settlers II is installed in (the one with "
        "S2.EXE). The game files are copied into ReSettlered II's data folder, so the "
        "folder is not needed afterwards.",
    [T_WELCOME_COPY_APP] = "Choose the folder The Settlers II is installed in (the one with "
        "S2.EXE). The game files are copied into the app, so the folder is not needed afterwards.",
    [T_COMFORT_PATCHES] = "Turn on the comfort patches",
    [T_COMFORT_HINT] = "Move the map with the keys, grab it with the middle or right "
        "mouse button, zoom with the wheel, game speed up to 4x.",
    [T_COMFORT_HINT_TOUCH] = "Grab the map with a finger, zoom with two fingers, game "
        "speed up to 4x.",
    [T_GAME_PATCHES] = "Turn on the game patches",
    [T_GAME_HINT] = "Seafaring in free games, with harbour sites for maps that have none, "
        "and fixes of the ship transport. Each patch can be switched later under Patches.",
    [T_CHOOSE_FOLDER] = "Choose game folder…",
    [T_COPY_TITLE] = "Copying the game files",
    [T_COPY_FROM] = "from %s",
    [T_COPY_AMOUNT] = "%d of %d MB",
    [T_DS_TITLE] = "Maps from The Settlers DS",
    [T_DS_TEXT] = "The Settlers DS has over a hundred maps for the free game that never "
        "came out on the PC. Choose an image of your cartridge (an .nds file) to add "
        "them, and the game's map chooser lists them under \"Settlers DS\". Its music "
        "comes along too, under Settings, Music. You can also do this later under Maps.",
    [T_DS_CHOOSE] = "Choose image…",
    [T_SKIP] = "Skip",
    [T_TRANSLATE_TITLE] = "Translating the game",
    [T_TRANSLATE_TEXT] = "S2.EXE is translated into code for this device. This takes a "
        "few seconds and happens again after an update of ReSettlered II or the game.",
    [T_GCC_TITLE] = "Compiling the game",
    [T_GCC_TEXT] = "Compiling the translated game into faster code: file %d of %d.",
    [T_GCC_FAILED] = "The faster code could not be built. The game runs, only slower.",
    [T_PLAY] = "Play",
    [T_MAPS] = "Maps",
    [T_SETTINGS] = "Settings",
    [T_TOOLS] = "Tools",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, German",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, English, French or Polish",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 from GOG",
    [T_GAME_COPIED] = "The game has been copied.",
    [T_MAPS_TEXT] = "Your own maps (.swd and .wld) show up in the free game's map "
        "chooser, in the game's section for your own maps. Maps from Settlers DS get "
        "their own button there.",
    [T_MAPS_COUNT] = "Your maps: %d    Maps from Settlers DS: %d",
    [T_DS_IMPORT] = "Maps from Settlers DS…",
    [T_MAP_IMPORT] = "Import a map…",
    [T_MAPS_OPEN] = "Open the \"Own\" folder",
    [T_DS_DONE] = "Added %d maps from Settlers DS.",
    [T_MAP_DONE] = "Added the map as %s.",
    [T_SETTINGS_TEXT] = "These apply from the next game start. All other settings are "
        "in the game under Options.",
    [T_SET_FULLSCREEN] = "Fullscreen: %s",
    [T_SET_SCALING] = "Scaling: %s",
    [T_SET_MUSIC] = "Music: %s",
    [T_SET_SOUNDFONT] = "SoundFont: %s",
    [T_SOUNDFONT_NONE] = "none",
    [T_SOUNDFONT_HINT] = "General MIDI needs a SoundFont, FM does not. The SoundFont button "
        "gets one.",
    [T_SOUNDFONT_DONE] = "Added the SoundFont %s. It plays when Music is set to General MIDI.",
    [T_NOT_SOUNDFONT] = "That is not a SoundFont (.sf2).",
    [T_SF_TITLE] = "SoundFont",
    [T_SF_TEXT] = "ReSettlered II can download the SoundFont GeneralUser GS 2.0.3 by "
        "S. Christian Collins (31 MB). It costs nothing, and its license allows using it "
        "in programs like this one; the license text is saved along with it. Or choose a "
        ".sf2 file of your own.",
    [T_SF_DOWNLOAD] = "Download",
    [T_SF_CHOOSE] = "Choose a file…",
    [T_SF_LICENSE] = "Read the license",
    [T_SF_LOADING] = "Downloading GeneralUser GS: %d of %d MB",
    [T_DOWNLOAD_FAILED] = "The download failed.",
    [T_CANCEL] = "Cancel",
    [T_SET_LANGUAGE] = "Language: %s",
    [T_SET_PATCHES] = "Patches",
    [T_SET_FPS] = "Show frame rate: %s",
    [T_RISK_TITLE] = "Turn on a game patch?",
    [T_RISK_TEXT] = "This patch changes how the game plays. It takes effect at once, in a "
        "running game and in the saved games you load. Games started without it may run "
        "into errors; save first if a game matters to you.",
    [T_RISK_CONFIRM] = "Turn on",
    [T_RISK_CANCEL] = "Cancel",
    [T_SET_LOG] = "Log: %s",
    [T_ON] = "on",
    [T_OFF] = "off",
    [T_SHARP] = "sharp pixels",
    [T_SMOOTH] = "smooth",
    [T_MUSIC_AUTO] = "automatic",
    [T_MUSIC_FM] = "FM",
    [T_MUSIC_GM] = "General MIDI",
    [T_MUSIC_DS] = "Settlers DS",
    [T_PATCHES_TEXT] = "What is not ticked stays as in the original. The game has the "
        "same list under Options, ReSettlered II.",
    [T_GROUP_COMFORT] = "Comfort",
    [T_GROUP_GAME] = "Game",
    [T_GROUP_FIX] = "Fixes",
    [T_GROUP_CHEAT] = "Cheats",
    [T_P_CAMERA_KEYS] = "Move the map with keys",
    [T_P_CAMERA_SPEED] = "Key scrolling speed: %s",
    [T_SLOW] = "slow",
    [T_NORMAL] = "normal",
    [T_FAST] = "fast",
    [T_P_MIDDLE_DRAG] = "Middle button drags the map",
    [T_P_DRAG_BOARD] = "Right button grabs the map",
    [T_P_DRAG_BOARD_TOUCH] = "Finger grabs the map",
    [T_P_WHEEL_ZOOM] = "Wheel zoom",
    [T_P_WHEEL_ZOOM_TOUCH] = "Zoom with two fingers",
    [T_P_POINTER_STAYS] = "Activity window: pointer stays put",
    [T_P_ACTIVITY_FOCUS] = "Activity window: autofocus",
    [T_P_SMOOTH_SCROLL] = "Smooth scrolling",
    [T_P_SMOOTH_FIGURES] = "Figures walk smoothly",
    [T_P_DISPLAY_PACE] = "Frame rate of the display",
    [T_P_MAX_FPS] = "At most: %s",
    [T_FPS_DISPLAY] = "as the display",
    [T_P_SPEED] = "Game speed up to 4x (V)",
    [T_P_SPEED_TOUCH] = "Game speed up to 4x",
    [T_P_SPEED_START] = "Speed at start: %dx",
    [T_P_MUSIC_SHUFFLE] = "Shuffle the music",
    [T_P_SHUFFLE_ROUNDS] = "Plays per song: %d",
    [T_P_SEAFARING] = "Seafaring in free games",
    [T_P_HARBOUR_SITES] = "Generate harbour sites",
    [T_P_SHIP_FIXES] = "Fix the ship transport",
    [T_P_FIX_SHARE] = "No empty ship trips",
    [T_P_FIX_WANT] = "No harbour wants left standing",
    [T_P_FIX_ANCHOR] = "No crash when a harbour falls",
    [T_P_ALL_CHAPTERS] = "Roman campaign: all chapters open",
    [T_P_ALL_LANDS] = "World campaign: all lands open",
    [T_LOG_NORMAL] = "normal",
    [T_LOG_DEBUG] = "detailed",
    [T_LOG_TRACE] = "everything",
    [T_TOOLS_TEXT] = "Help for when something goes wrong. Attach the log to a bug "
        "report on GitHub.",
    [T_CHANGE_FOLDER] = "Change game folder…",
    [T_RETRANSLATE] = "Translate again",
    [T_CHECK] = "Check the game copy",
    [T_OPEN_SAVES] = "Open saved games",
    [T_OPEN_DATA] = "Open data folder",
    [T_OPEN_LOG] = "Open the log",
    [T_CHECK_OK] = "The game copy is complete: %s.",
    [T_CHECK_BAD] = "The game copy is missing something. Please choose the game folder "
        "again under Tools.",
    [T_TRANSLATED] = "S2.EXE has been translated again.",
    [T_NOT_DS] = "That is not an image of The Settlers DS.",
    [T_NOT_MAP] = "That is not a map of The Settlers II.",
    [T_NOT_SAVED] = "The maps could not be saved.",
    [T_NO_EXE] = "That folder has no S2.EXE.",
    [T_UNKNOWN_EXE] = "ReSettlered II does not know this S2.EXE. It supports GOG's "
        "Gold Edition 1.51 in German, French, Polish and English (US).",
    [T_INCOMPLETE] = "That folder lacks game files.",
    [T_COPY_FAILED] = "Copying failed.",
    [T_TRANSLATE_FAILED] = "Translating S2.EXE failed.",
    [T_GAME_FAILED] = "The game stopped with an error:",
    [T_GAME_CRASHED] = "The game stopped unexpectedly (code %d).",
    [T_GAME_NOT_STARTED] = "The game could not be started:",
    [T_SEE_LOG] = "Details are in the log.",
    [T_UPDATE_AVAILABLE] = "ReSettlered II %s is available.",
    [T_UPDATE_BUTTON] = "Update",
    [T_UPDATE_TITLE] = "Updating ReSettlered II",
    [T_UPDATE_TEXT] = "Downloading and installing version %s. ReSettlered II restarts "
        "when it is done.",
    [T_UPDATE_FAILED] = "The update failed.",
    [T_SET_UPDATES] = "Updates: %s",
    [T_UPD_STABLE] = "stable",
    [T_UPD_NIGHTLY] = "nightly",
    [T_CHECK_UPDATES] = "Check for updates",
    [T_UPDATE_NONE] = "ReSettlered II is up to date.",
    [T_UPDATE_CHECK_FAILED] = "Could not reach GitHub to check for updates. Details are "
        "in the log.",
    [T_UPDATE_SELF_BUILT] = "This copy was built from source and does not update "
        "itself. Use git pull to get the new version.",
    [T_UPDATE_BROWSER] = "The browser is downloading the new version. Tap the "
        "downloaded file and Android installs it over this one.",
    [T_PREPARED] = "Ready to play",
    [T_LANGUAGE_TITLE] = "Language",
    /* the phone's buttons over the game (hud.c), 84 design pixels wide */
    [T_HUD_SPEED] = "Speed",
    [T_HUD_PAUSE] = "Pause",
    [T_TURN_TITLE] = "Turn your tablet",
    [T_TURN_TEXT] = "ReSettlered II is played in landscape. If the screen does not turn "
        "with the tablet, switch on auto-rotate in the quick settings.",
    [T_DOWNGRADE_TITLE] = "Older version",
    [T_DOWNGRADE_TEXT] = "This version is older than the one that ran last (built %s, "
        "this one %s). That is fine: saved games, settings and game files stay as they "
        "are. Patches this version does not have yet are missing here; games played "
        "with them go on without them.",
    [T_PROJECTS_BUTTON] = "Discover other ReSettlered projects",
    [T_PROJECTS_TITLE] = "ReSettlered projects",
    [T_PROJECT_S4] = "The Settlers IV Gold Edition from GOG, recompiled into a native program "
        "the same way as ReSettlered II.",
    [T_PROJECT_OPEN] = "Open on GitHub",
    [T_DISCORD] = "Join Discord",
    [T_DATA_TITLE] = "Data folder",
    [T_DATA_TEXT] = "Your saved games, settings and log go into a folder that a file manager or a "
        "computer over USB can open. For that, Android asks once for access to all files. The copy "
        "of the game and its translation stay inside the app.",
    [T_DATA_MOVE] = "What ReSettlered II has saved so far moves there.",
    [T_DATA_AT] = "Data folder: %s",
    [T_DATA_LOST] = "ReSettlered II can no longer write to %s. Allow access again or choose "
        "another folder.",
    [T_DATA_USE] = "Use this folder",
    [T_DATA_PICK] = "Other folder…",
    [T_DATA_APP] = "Keep in the app…",
    [T_DATA_APP_WARN] = "Your saved games, settings and log then stay inside the app. No file "
        "manager and no computer over USB can open them, so you cannot back up your saved games "
        "or attach the log to a bug report. Clearing the app's data, or uninstalling it without "
        "keeping its data, deletes them. You can still choose a data folder later under Tools.",
    [T_DATA_APP_USE] = "Keep in the app",
    [T_DATA_IN_APP] = "Data folder: inside the app, out of reach of file managers.",
    [T_DATA_CHANGE] = "Change data folder…",
    [T_DATA_MOVING] = "Moving your data…",
    [T_DATA_ACCESS] = "Without access to all files, ReSettlered II cannot write outside the app. "
        "You can keep the data in the app instead.",
    [T_DATA_OCCUPIED] = "This folder holds other files. Choose an empty folder or one that "
        "ReSettlered II used before.",
    [T_DATA_REMOTE] = "Choose a folder on this device's storage.",
    [T_DATA_FAILED] = "The data could not be moved. Check the free space and the folder's access.",
};
