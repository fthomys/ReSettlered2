/* Game addresses of the English (UK) S2.EXE 1.51
 * (sha256 38ad44d1d10313f5527771cdf7a11aab6cc7eaecc35e2753f3995f1fe9137613).
 *
 * Made from v151_de/addr.h with tools/addrmap.py; see there for what the
 * names mean. The two builds come from the same sources: code up to
 * 0x45fac6 sits at the same place, the menu code after it is laid out a
 * little differently, and everything behind 0x4623c2 is 0x30 bytes lower.
 *
 * LANGUAGE was checked by hand. The German build starts the word at 1, so
 * it lives in initialised data; here it starts at 0 and sits with the
 * zeroed variables. The four instructions that disagree with that read the
 * word next to it (mov eax, [0x5f7924]; sar eax, 16 in the German build). */
#ifndef S2R_ADDR_H
#define S2R_ADDR_H

/* Functions */
#define FN_RES_MAX          004236f4    /* highest resolution index the memory allows */
#define FN_GAME_KEY         00443ffc    /* game window key handler */
#define FN_FILE_READ        004803bb    /* EAX file, EDX buffer, EBX size */
#define RET_HELP_READ       0x445245u   /* file read for the text help window */
#define GAME_KEY_TABLE      0x443e54u   /* game window jump table indexed by scancode - 2 */
#define FN_MAP_DRAW         00448b58    /* draws a map view */
#define FN_DRAW_FIGURE      0041b174    /* draws figure EAX at node pixel EBX, ECX; 3 stack arguments */
#define FN_SHIPS_HARBOUR_GONE 00440b57    /* EAX ship list, EDX harbour: resets the transport ships bound for it */
#define FN_MENU_INIT        0045e70d    /* EAX the menu window: sets it up and reads SAVE\MISSION.DAT into +0x10c */
#define FN_WORLD_OPEN       00417411    /* AL world mission (0..8): AX 1 if it may be played */
#define FN_POOL_LAST        00479b80    /* EAX pool list: the highest index in use */
#define FN_SHIP_ALIVE       0044081a    /* EAX ship record: AX nonzero if in use */
#define FN_ROUTE_FREE       0043d9ac    /* EAX route list, EDX address of the route index word */
#define FN_REQUEST_DELETE   0042b678    /* EAX request list, EDX address of the request index word */
#define FN_UNWANT_WARE      00442bd5    /* EDX harbour, BL ware: one want and land order less */
#define FN_UNWANT_FIGURE    00442c2d    /* EDX harbour, BL job: the same for figures */
#define FN_WARE_SHARE       004430f4    /* EAX harbour list, EDX target harbour, BL ware, ECX stock: how many to load */
#define FN_HARBOUR_STORE    00442b10    /* EAX harbour record: its storehouse */
#define FN_STORE_REFUSES    00431690    /* EAX storehouse, EDX ware: nonzero if it takes none */
#define FN_STORE_WANTS_ALL  00431792    /* EAX storehouse, EDX ware: nonzero if it takes all */
#define FN_HARBOUR_ALIVE    0044281a    /* EAX harbour record: AX nonzero if in use */
#define FN_MAP_EVENT        00448cd0    /* map view events */
#define FN_MAP_SCROLL       004491ac    /* scrolls a map view */
#define FN_BUTTON_NEW       0044e258    /* button from a descriptor */
#define FN_TEXT_NEW         0044fa70    /* text widget from a string */
#define FN_TEXT             004508a8    /* text by ID */
#define FN_MENU_EVENT       0045ee7a    /* menu page events */
#define FN_MENU_BUILD       0045f8da    /* builds a menu page */
#define FN_MENU_BUTTONS     00460f7c    /* adds buttons from descriptors */
#define FN_MENU_ADD         00460ff0    /* adds a widget to a page */
#define FN_MENU_BACKGROUND  0046107a    /* loads a page's background */
#define FN_MENU_SHOW        00461309    /* switches a page to another number */
#define FN_RENDER_MAP       00477358    /* renders the landscape of a view */
#define FN_HEAP_ALLOC       0047f4c4    /* memory from the game's heap: EAX the heap, EDX bytes */
#define FN_WIDGET_ALLOC     0047fb74    /* memory for a widget */
#define FN_WINDOW_RUN       00486b50    /* one pass of a window loop: screen copies, pointer, events */
#define FN_WINDOW_QUEUE     00486f10    /* hands a window's event queue on */
#define FN_MASK_ROW         004875ac    /* row lookup of run-length bitmaps */
#define FN_PICTURE          0048ef85    /* picture by name from an archive */
#define FN_SET_VIDEO_MODE   00490c45    /* sets the VESA mode in DX (examples/mods/video-log) */
#define FN_FRAME_PICTURES   00491702    /* picks the frame pictures for the screen */
#define FN_TEXT_WIDTH       00494b4c    /* width of a string in a font */

/* Seafaring (seafaring.c) */
#define FN_MAP_LOAD         0041463d    /* loads the map of a new game from MAP_FILE */
#define FN_BUILDING_WINDOW  0045633b    /* builds a building's window */
#define FN_ARCHIVE_LOAD     004815bb    /* loads a picture archive, file name in EAX */

/* The map chooser (maps.c) */
#define FN_MAP_CHOOSER       004521e4    /* builds the map chooser window of the free game */
#define FN_MAP_CHOOSER_EVENT 00452bbc    /* its events: BX the item, one stack argument */
#define FN_MAP_LIST          004525bc    /* fills its list: EAX window, DL 0 own (worlds), 1 old, 2 new maps */
#define FN_WINDOW_BUTTON     0044e1d4    /* button for a window: EAX memory, EDX rectangle, EBX text, stack item and help text */
#define FN_WINDOW_ADD        00485a88    /* adds widget EDX to window EAX */

/* The productivity window (prodfix.c) */
#define FN_PROD_WINDOW      004639a9    /* EAX the window, its vtable set: builds the rows of the productivity window */

/* The activity window (pointer.c, focus.c) */
#define FN_POINTER_TO       004454e4    /* EAX the game window, EDX, EBX where its pointer goes, CX 1 to add its +0x98 to x */
#define FN_ACTIVITY_REFRESH 0045b76f    /* EAX the activity window: moves it and gives it the buttons of another clicked spot */
#define FN_WINDOW_ACTIVATE  00486bec    /* EAX the game window, EDX one of its windows: makes it the active window, on top */

/* The music (shuffle.c) */
#define FN_MIDI_SONG        004140ce    /* AX song 1 to 14: stops the music and plays it as MIDI, for ever */

/* Return addresses that tell callers apart */
#define RET_STARTUP_MAX     0x41042fu   /* FN_RES_MAX after reading RES.DAT */
#define RET_MENU_MAX        0x460cd6u   /* FN_RES_MAX building the resolution menu */
#define RET_MENU_INFO       0x460d02u   /* FN_TEXT for "Maximale Auflösung: %s" */

/* Data */
#define GAME_WINDOW_VTABLE  0x574ff8u
#define GAME_WINDOW         0x6168a8u   /* pointer: the game window being handled; a map view's events set their own */
#define MUSIC_MODE          0x5f7c7du   /* word: 0 no music, 1 MIDI, 2 audio CD */
#define SONG_PLAYING        0x616b54u   /* byte: a MIDI song is loaded */
#define SONG_NUMBER         0x616b55u   /* word: that song */
#define SONG_SEQUENCE       0x616b5bu   /* pointer: its AIL sequence */
#define LANGUAGE            0x601210u   /* word: 1 German, else English */
#define SPEED               0x5f790eu   /* word: simulation steps per frame */
#define FIGURES             0x5faa80u   /* pointer: the figure records */
#define FIGURE_SIZE         0x5faa84u   /* dword: bytes per figure record (0x12) */
#define GAME_TIME           0x60127cu   /* dword: simulation steps so far, 7.5 a second at speed 1 */
#define ROUTES              0x601cecu   /* the route list (pool) */
#define SHIPS               0x5faae4u   /* pointer: the ship records */
#define SHIP_SIZE           0x5faae8u   /* dword: bytes per ship record (0xaa) */
#define REQUESTS            0x5faa94u   /* pointer: the request records */
#define REQUEST_SIZE        0x5faa98u   /* dword: bytes per request record (0xc) */
#define HARBOURS            0x5faaf8u   /* pointer: the harbour records */
#define HARBOUR_SIZE        0x5faafcu   /* dword: bytes per harbour record (0x103) */
#define TEXT_STYLES         0x5fc6e6u   /* 34 bytes per text style, font number first */
#define RES_BUTTONS         0x5fd7b0u   /* descriptors: 640, 800, 1024, then "Zurück" */
#define MASK_NAMES          0x5ff19cu   /* 4 sizes x 3 names of 10 bytes, then msk12_1r */
#define RES_CHOICE          0x601252u   /* word: chosen resolution index 0-3 */
#define SHADE_TABLE         0x601232u   /* pointer: the darkening table object, 256 bytes at +6 (0x489535) */
#define PAUSED              0x601268u   /* word: the game is paused */
#define SCREEN              0x6189f4u   /* screen object: int16 width at +4, height at +6 */
#define FRAME_SIZE          0x618b08u   /* byte: 0-3 for the 640/800/1024/1280 pictures */
#define FONTS               0x618b14u   /* font objects by number */

/* Game, map and graphics (seafaring.c) */
#define GAME_TYPE           0x5f7c5eu   /* word: 0 free game, 1 Roman campaign, 2 probably the world campaign */
#define MAP_FILE            0x5f7db5u   /* file name of the map being loaded */
#define MAP_TITLE           0x5f7e81u   /* title of the map being played, 20 bytes; saved games keep it */
#define MAP_AREAS           0x601320u   /* 250 areas of 9 bytes: type (1 land, 2 water), x, y, size */
#define MAP_WIDTH           0x618adcu   /* word: nodes per row */
#define MAP_HEIGHT          0x618adau   /* word: rows */
#define LAYER_QUALITY       0x618aa8u   /* pointer: building quality per node (& 7 == 4: castle) */
#define LAYER_AREA          0x618ac0u   /* pointer: area number per node */
#define LAYER_TERRAIN       0x618ad4u   /* pointer: first terrain byte per node, 0x40 a harbour site */
#define GRAPHICS            0x601222u   /* pointer: the graphics object of the game, ship archive at +0x140 */
#define SHIP_GRAPHICS       0x60122au   /* pointer: the ship archive, 0 when not loaded */
#define PICTURE_SET_Y       0x601270u   /* word: nonzero picks the Y set of pictures (BOOT_Y, MAP_n_Y) */
#define SHIP_FILE_Y         0x5705c7u   /* "DATA\BOOT_Y.LST" */
#define SHIP_FILE_Z         0x5705d7u   /* "DATA\BOOT_Z.LST" */

/* The map chooser (maps.c) */
#define OWN_MAPS_DIR        0x570cefu   /* "worlds", the directory of the own maps */

#endif
