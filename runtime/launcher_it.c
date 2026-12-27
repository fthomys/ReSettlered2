/* Italian texts of the launcher window (launcher.h). */
#include "launcher.h"

const char *const launcher_it[T_COUNT] = {
    [T_SUBTITLE] = "per The Settlers II Gold Edition",
    [T_QUIT] = "Esci",
    [T_BACK] = "Indietro",
    [T_OK] = "OK",
    [T_ERROR] = "Errore",
    [T_WELCOME_TITLE] = "Benvenuto",
    [T_WELCOME_TEXT] = "Con ReSettlered II gioca a The Settlers II Gold Edition come "
        "programma nativo, senza DOSBox. Il gioco non è incluso. Le serve una copia propria: "
        "la Gold Edition 1.51 di GOG in tedesco, francese, polacco o inglese (US).",
    [T_WELCOME_COPY] = "Scelga la cartella in cui è installato The Settlers II (quella "
        "con S2.EXE). I file del gioco vengono copiati nella cartella dati di "
        "ReSettlered II, quindi la cartella non serve più dopo.",
    [T_WELCOME_COPY_APP] = "Scelga la cartella in cui è installato The Settlers II (quella "
        "con S2.EXE). I file del gioco vengono copiati nell'app, quindi la cartella non serve "
        "più dopo.",
    [T_COMFORT_PATCHES] = "Attiva le patch di comodità",
    [T_COMFORT_HINT] = "Spostare la mappa con i tasti, afferrarla con il tasto centrale o "
        "destro, ingrandire con la rotella, velocità di gioco fino a 4x.",
    [T_COMFORT_HINT_TOUCH] = "Afferrare la mappa con un dito, ingrandire con due dita, "
        "velocità di gioco fino a 4x.",
    [T_GAME_PATCHES] = "Attiva le patch del gioco",
    [T_GAME_HINT] = "Navigazione nel gioco libero, con punti porto per le mappe che non "
        "ne hanno, e correzioni del trasporto navale. Ogni patch si può attivare o "
        "disattivare in seguito sotto Patch.",
    [T_CHOOSE_FOLDER] = "Scegli la cartella del gioco…",
    [T_COPY_TITLE] = "Copia dei file del gioco",
    [T_COPY_FROM] = "da %s",
    [T_COPY_AMOUNT] = "%d di %d MB",
    [T_DS_TITLE] = "Mappe da The Settlers DS",
    [T_DS_TEXT] = "The Settlers DS ha oltre cento mappe per il gioco libero che non sono "
        "mai uscite su PC. Scelga un'immagine della Sua cartuccia (un file .nds) per "
        "aggiungerle: la scelta delle mappe nel gioco le elencherà sotto «Settlers DS». "
        "Arriva anche la musica, sotto Impostazioni, Musica. Può farlo anche più tardi "
        "sotto Mappe.",
    [T_DS_CHOOSE] = "Scegli immagine…",
    [T_SKIP] = "Salta",
    [T_TRANSLATE_TITLE] = "Traduzione del gioco",
    [T_TRANSLATE_TEXT] = "S2.EXE viene tradotto in codice per questo dispositivo. "
        "Richiede qualche secondo e viene rifatto dopo un aggiornamento di ReSettlered II "
        "o del gioco.",
    [T_GCC_TITLE] = "Compilazione del gioco",
    [T_GCC_TEXT] = "Compilazione del gioco tradotto in codice più veloce: file %d di %d.",
    [T_GCC_FAILED] = "Non è stato possibile compilare il codice più veloce. Il gioco "
        "funziona, solo più lentamente.",
    [T_PLAY] = "Gioca",
    [T_MAPS] = "Mappe",
    [T_SETTINGS] = "Impostazioni",
    [T_TOOLS] = "Strumenti",
    [T_EDITION_DE] = "Die Siedler II Gold Edition 1.51, tedesca",
    [T_EDITION_EN] = "The Settlers II Gold Edition 1.51, inglese, francese o polacco",
    [T_EDITION_GOG] = "The Settlers II Gold Edition 1.51 di GOG",
    [T_GAME_COPIED] = "Il gioco è stato copiato.",
    [T_MAPS_TEXT] = "Le Sue mappe (.swd e .wld) compaiono nel gioco libero nella scelta "
        "delle mappe, nella sezione per le mappe proprie. Le mappe da Settlers DS hanno "
        "lì un pulsante dedicato.",
    [T_MAPS_COUNT] = "Mappe proprie: %d    Mappe da Settlers DS: %d",
    [T_DS_IMPORT] = "Mappe da Settlers DS…",
    [T_MAP_IMPORT] = "Importa una mappa…",
    [T_MAPS_OPEN] = "Apri la cartella «Proprie»",
    [T_DS_DONE] = "Aggiunte %d mappe da Settlers DS.",
    [T_MAP_DONE] = "Mappa aggiunta come %s.",
    [T_SETTINGS_TEXT] = "Queste impostazioni valgono dal prossimo avvio del gioco. Tutte "
        "le altre sono nel gioco sotto Opzioni.",
    [T_SET_FULLSCREEN] = "Schermo intero: %s",
    [T_SET_SCALING] = "Scalatura: %s",
    [T_SET_MUSIC] = "Musica: %s",
    [T_SET_SOUNDFONT] = "SoundFont: %s",
    [T_SOUNDFONT_NONE] = "nessuna",
    [T_SOUNDFONT_HINT] = "General MIDI richiede una SoundFont, FM no. Il pulsante "
        "SoundFont ne carica una.",
    [T_SOUNDFONT_DONE] = "Aggiunta la SoundFont %s. Suona quando la musica è impostata su "
        "General MIDI.",
    [T_NOT_SOUNDFONT] = "Questa non è una SoundFont (.sf2).",
    [T_SF_TITLE] = "SoundFont",
    [T_SF_TEXT] = "ReSettlered II può scaricare la SoundFont GeneralUser GS 2.0.3 di "
        "S. Christian Collins (31 MB). È gratuita e la sua licenza ne permette l'uso in "
        "programmi come questo; il testo della licenza viene salvato insieme. Oppure "
        "scelga un Suo file .sf2.",
    [T_SF_DOWNLOAD] = "Scarica",
    [T_SF_CHOOSE] = "Scegli un file…",
    [T_SF_LICENSE] = "Leggi la licenza",
    [T_SF_LOADING] = "Scaricando GeneralUser GS: %d di %d MB",
    [T_DOWNLOAD_FAILED] = "Il download non è riuscito.",
    [T_CANCEL] = "Annulla",
    [T_SET_LANGUAGE] = "Lingua: %s",
    [T_SET_PATCHES] = "Patch",
    [T_SET_FPS] = "Mostra frequenza fotogrammi: %s",
    [T_RISK_TITLE] = "Attivare una patch del gioco?",
    [T_RISK_TEXT] = "Questa patch cambia il funzionamento del gioco. Ha effetto subito, "
        "nel gioco in corso e nei salvataggi che carica. I giochi iniziati senza "
        "potrebbero dare errori; salvi prima se il gioco Le importa.",
    [T_RISK_CONFIRM] = "Attiva",
    [T_RISK_CANCEL] = "Annulla",
    [T_SET_LOG] = "Log: %s",
    [T_ON] = "attivo",
    [T_OFF] = "disattivo",
    [T_SHARP] = "pixel nitidi",
    [T_SMOOTH] = "morbido",
    [T_MUSIC_AUTO] = "automatica",
    [T_MUSIC_FM] = "FM",
    [T_MUSIC_GM] = "General MIDI",
    [T_MUSIC_DS] = "Settlers DS",
    [T_PATCHES_TEXT] = "Ciò che non è spuntato resta come nell'originale. Nel gioco trova "
        "la stessa lista sotto Opzioni, ReSettlered II.",
    [T_GROUP_COMFORT] = "Comodità",
    [T_GROUP_GAME] = "Gioco",
    [T_GROUP_FIX] = "Correzioni",
    [T_GROUP_CHEAT] = "Trucchi",
    [T_P_CAMERA_KEYS] = "Sposta la mappa con i tasti",
    [T_P_CAMERA_SPEED] = "Velocità dei tasti: %s",
    [T_SLOW] = "lenta",
    [T_NORMAL] = "normale",
    [T_FAST] = "rapida",
    [T_P_MIDDLE_DRAG] = "Il tasto centrale trascina la mappa",
    [T_P_DRAG_BOARD] = "Il tasto destro afferra la mappa",
    [T_P_DRAG_BOARD_TOUCH] = "Il dito afferra la mappa",
    [T_P_WHEEL_ZOOM] = "Zoom con la rotella",
    [T_P_WHEEL_ZOOM_TOUCH] = "Zoom con due dita",
    [T_P_POINTER_STAYS] = "Finestra attività: il puntatore resta fermo",
    [T_P_ACTIVITY_FOCUS] = "Finestra attività: focus automatico",
    [T_P_SMOOTH_SCROLL] = "Scorrimento fluido",
    [T_P_SMOOTH_FIGURES] = "Figure animate in modo fluido",
    [T_P_DISPLAY_PACE] = "Frequenza fotogrammi del display",
    [T_P_MAX_FPS] = "Al massimo: %s",
    [T_FPS_DISPLAY] = "come il display",
    [T_P_SPEED] = "Velocità di gioco fino a 4x (V)",
    [T_P_SPEED_TOUCH] = "Velocità di gioco fino a 4x",
    [T_P_SPEED_START] = "Velocità iniziale: %dx",
    [T_P_MUSIC_SHUFFLE] = "Musica in ordine casuale",
    [T_P_SHUFFLE_ROUNDS] = "Riproduzioni per brano: %d",
    [T_P_SEAFARING] = "Navigazione nel gioco libero",
    [T_P_HARBOUR_SITES] = "Genera punti porto",
    [T_P_SHIP_FIXES] = "Correggi il trasporto navale",
    [T_P_FIX_SHARE] = "Nessun viaggio a vuoto",
    [T_P_FIX_WANT] = "Nessuna richiesta di porto in sospeso",
    [T_P_FIX_ANCHOR] = "Nessun crash quando un porto cade",
    [T_P_ALL_CHAPTERS] = "Campagna romana: tutti i capitoli aperti",
    [T_P_ALL_LANDS] = "Campagna mondiale: tutte le terre aperte",
    [T_LOG_NORMAL] = "normale",
    [T_LOG_DEBUG] = "dettagliato",
    [T_LOG_TRACE] = "tutto",
    [T_TOOLS_TEXT] = "Aiuto per quando qualcosa va storto. Alleghi il log a una "
        "segnalazione di bug su GitHub.",
    [T_CHANGE_FOLDER] = "Cambia cartella del gioco…",
    [T_RETRANSLATE] = "Traduci di nuovo",
    [T_CHECK] = "Verifica la copia del gioco",
    [T_OPEN_SAVES] = "Apri i salvataggi",
    [T_OPEN_DATA] = "Apri la cartella dati",
    [T_OPEN_LOG] = "Apri il log",
    [T_CHECK_OK] = "La copia del gioco è completa: %s.",
    [T_CHECK_BAD] = "Manca qualcosa alla copia del gioco. Scelga di nuovo la cartella del "
        "gioco sotto Strumenti.",
    [T_TRANSLATED] = "S2.EXE è stato tradotto di nuovo.",
    [T_NOT_DS] = "Questa non è un'immagine di The Settlers DS.",
    [T_NOT_MAP] = "Questa non è una mappa di The Settlers II.",
    [T_NOT_SAVED] = "Non è stato possibile salvare le mappe.",
    [T_NO_EXE] = "In questa cartella non c'è S2.EXE.",
    [T_UNKNOWN_EXE] = "ReSettlered II non conosce questo S2.EXE. Supporta la Gold Edition "
        "1.51 di GOG in tedesco, francese, polacco e inglese (US).",
    [T_INCOMPLETE] = "In questa cartella mancano file del gioco.",
    [T_COPY_FAILED] = "La copia non è riuscita.",
    [T_TRANSLATE_FAILED] = "La traduzione di S2.EXE non è riuscita.",
    [T_GAME_FAILED] = "Il gioco si è fermato con un errore:",
    [T_GAME_CRASHED] = "Il gioco si è fermato inaspettatamente (codice %d).",
    [T_GAME_NOT_STARTED] = "Non è stato possibile avviare il gioco:",
    [T_SEE_LOG] = "I dettagli sono nel log.",
    [T_UPDATE_AVAILABLE] = "ReSettlered II %s è disponibile.",
    [T_UPDATE_BUTTON] = "Aggiorna",
    [T_UPDATE_TITLE] = "Aggiornamento di ReSettlered II",
    [T_UPDATE_TEXT] = "Download e installazione della versione %s. Al termine "
        "ReSettlered II si riavvia.",
    [T_UPDATE_FAILED] = "L'aggiornamento non è riuscito.",
    [T_SET_UPDATES] = "Aggiornamenti: %s",
    [T_UPD_STABLE] = "stabile",
    [T_UPD_NIGHTLY] = "nightly",
    [T_CHECK_UPDATES] = "Cerca aggiornamenti",
    [T_UPDATE_NONE] = "ReSettlered II è aggiornato.",
    [T_UPDATE_CHECK_FAILED] = "Impossibile raggiungere GitHub per cercare aggiornamenti. "
        "I dettagli sono nel log.",
    [T_UPDATE_SELF_BUILT] = "Questa copia è stata compilata dai sorgenti e non si aggiorna "
        "da sola. Usi git pull per ottenere la nuova versione.",
    [T_UPDATE_BROWSER] = "Il browser sta scaricando la nuova versione. Tocchi il file "
        "scaricato e Android la installerà sopra questa.",
    [T_PREPARED] = "Pronto per giocare",
    [T_LANGUAGE_TITLE] = "Lingua",
    [T_HUD_SPEED] = "Velocità",
    [T_HUD_PAUSE] = "Pausa",
    [T_TURN_TITLE] = "Ruoti il tablet",
    [T_TURN_TEXT] = "ReSettlered II si gioca in orizzontale. Se lo schermo non ruota "
        "con il tablet, attivi la rotazione automatica nelle impostazioni rapide.",
    [T_DOWNGRADE_TITLE] = "Versione precedente",
    [T_DOWNGRADE_TEXT] = "Questa versione è più vecchia dell'ultima avviata (compilata il "
        "%s, questa il %s). Non è un problema: salvataggi, impostazioni e file del gioco "
        "restano come sono. Le patch che questa versione non ha ancora mancano qui; i "
        "giochi giocati con quelle proseguono senza.",
    [T_PROJECTS_BUTTON] = "Scopri gli altri progetti ReSettlered",
    [T_PROJECTS_TITLE] = "Progetti ReSettlered",
    [T_PROJECT_S4] = "The Settlers IV Gold Edition di GOG, ricompilato in un programma "
        "nativo come ReSettlered II.",
    [T_PROJECT_OPEN] = "Apri su GitHub",
    [T_DISCORD] = "Unisciti al Discord",
    [T_DATA_TITLE] = "Cartella dati",
    [T_DATA_TEXT] = "Salvataggi, impostazioni e log stanno in una cartella che può aprire con un "
        "gestore di file o da un computer via USB. Per questo Android chiede una volta l'accesso a "
        "tutti i file. La copia del gioco e la sua traduzione restano nell'app.",
    [T_DATA_MOVE] = "Quello che ReSettlered II ha salvato finora viene spostato lì.",
    [T_DATA_AT] = "Cartella dati: %s",
    [T_DATA_LOST] = "ReSettlered II non può più scrivere in %s. Consenta di nuovo l'accesso o "
        "scelga un'altra cartella.",
    [T_DATA_USE] = "Usa questa cartella",
    [T_DATA_PICK] = "Altra cartella…",
    [T_DATA_APP] = "Tieni nell'app…",
    [T_DATA_APP_WARN] = "Salvataggi, impostazioni e log restano allora nell'app. Nessun gestore "
        "di file e nessun computer via USB può aprirli: non potrà fare copie dei salvataggi né "
        "allegare il log a una segnalazione. Cancellare i dati dell'app, o disinstallarla senza "
        "tenerne i dati, li elimina. Può comunque scegliere una cartella dati più tardi in "
        "Strumenti.",
    [T_DATA_APP_USE] = "Tieni nell'app",
    [T_DATA_IN_APP] = "Cartella dati: nell'app, fuori dalla portata dei gestori di file.",
    [T_DATA_CHANGE] = "Cambia cartella dati…",
    [T_DATA_MOVING] = "Spostamento dei dati…",
    [T_DATA_ACCESS] = "Senza l'accesso a tutti i file ReSettlered II non può scrivere fuori "
        "dall'app. Può invece tenere i dati nell'app.",
    [T_DATA_OCCUPIED] = "Questa cartella contiene altri file. Scelga una cartella vuota o una già "
        "usata da ReSettlered II.",
    [T_DATA_REMOTE] = "Scelga una cartella nella memoria di questo dispositivo.",
    [T_DATA_FAILED] = "Non è stato possibile spostare i dati. Controlli lo spazio libero e "
        "l'accesso alla cartella.",
};
