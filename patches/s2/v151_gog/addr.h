/* Game addresses of the English (US) S2.EXE 1.51 that GOG sells
 * (sha256 2ca89f363618ff012e29d21d064e39f5b0980b63c93306941ff5232c2cf066d5).
 *
 * Made from v151_de/addr.h with tools/addrmap.py; see there for what the
 * names mean. This executable calls itself "The Settlers II Mission CD.
 * V1.51. Copyright BlueByte 1996": an earlier build of 1.51 than the
 * German and English Gold Edition ones. Much of the code is the same, but
 * it is 0x4f0 bytes shorter in 58 places; the game window's key handler,
 * for one, does not yet ignore keys while the game is paused. The
 * functions the patches use are the same code.
 *
 * LANGUAGE was checked by hand, as in v151_en/addr.h: the word starts at
 * 0 and sits with the zeroed variables; the four instructions that
 * disagree read the word next to it. */
#ifndef S2R_ADDR_H
#define S2R_ADDR_H

/* Functions */
#define FN_RES_MAX          00423634    /* highest resolution index the memory allows */
#define FN_GAME_KEY         00443eec    /* game window key handler */
#define FN_FILE_READ        0047fefb    /* EAX file, EDX buffer, EBX size */
#define RET_HELP_READ       0x444f99u   /* file read for the text help window */
#define GAME_KEY_TABLE      0x443d44u   /* game window jump table indexed by scancode - 2 */
#define FN_MAP_DRAW         00448868    /* draws a map view */
#define FN_DRAW_FIGURE      0041b0e4    /* draws figure EAX at node pixel EBX, ECX; 3 stack arguments */
#define FN_SHIPS_HARBOUR_GONE 00440a47    /* EAX ship list, EDX harbour: resets the transport ships bound for it */
#define FN_MENU_INIT        0045e34d    /* EAX the menu window: sets it up and reads SAVE\MISSION.DAT into +0x10c */
#define FN_WORLD_OPEN       0041738c    /* AL world mission (0..8): AX 1 if it may be played */
#define FN_POOL_LAST        004796c0    /* EAX pool list: the highest index in use */
#define FN_SHIP_ALIVE       0044070a    /* EAX ship record: AX nonzero if in use */
#define FN_ROUTE_FREE       0043d89c    /* EAX route list, EDX address of the route index word */
#define FN_REQUEST_DELETE   0042b568    /* EAX request list, EDX address of the request index word */
#define FN_UNWANT_WARE      00442ac5    /* EDX harbour, BL ware: one want and land order less */
#define FN_UNWANT_FIGURE    00442b1d    /* EDX harbour, BL job: the same for figures */
#define FN_WARE_SHARE       00442fe4    /* EAX harbour list, EDX target harbour, BL ware, ECX stock: how many to load */
#define FN_HARBOUR_STORE    00442a00    /* EAX harbour record: its storehouse */
#define FN_STORE_REFUSES    00431584    /* EAX storehouse, EDX ware: nonzero if it takes none */
#define FN_STORE_WANTS_ALL  00431686    /* EAX storehouse, EDX ware: nonzero if it takes all */
#define FN_HARBOUR_ALIVE    0044270a    /* EAX harbour record: AX nonzero if in use */
#define FN_MAP_EVENT        004489e0    /* map view events */
#define FN_MAP_SCROLL       00448ebc    /* scrolls a map view */
#define FN_BUTTON_NEW       0044df50    /* button from a descriptor */
#define FN_TEXT_NEW         0044f768    /* text widget from a string */
#define FN_TEXT             004505a0    /* text by ID */
#define FN_MENU_EVENT       0045eaaa    /* menu page events */
#define FN_MENU_BUILD       0045f454    /* builds a menu page */
#define FN_MENU_BUTTONS     00460ade    /* adds buttons from descriptors */
#define FN_MENU_ADD         00460b52    /* adds a widget to a page */
#define FN_MENU_BACKGROUND  00460bdc    /* loads a page's background */
#define FN_MENU_SHOW        00460e6b    /* switches a page to another number */
#define FN_RENDER_MAP       00476ea0    /* renders the landscape of a view */
#define FN_HEAP_ALLOC       0047f004    /* memory from the game's heap: EAX the heap, EDX bytes */
#define FN_WIDGET_ALLOC     0047f6b4    /* memory for a widget */
#define FN_WINDOW_RUN       00486690    /* one pass of a window loop: screen copies, pointer, events */
#define FN_WINDOW_QUEUE     00486a50    /* hands a window's event queue on */
#define FN_MASK_ROW         004870ec    /* row lookup of run-length bitmaps */
#define FN_PICTURE          0048eac5    /* picture by name from an archive */
#define FN_SET_VIDEO_MODE   00490785    /* sets the VESA mode in DX (examples/mods/video-log) */
#define FN_FRAME_PICTURES   00491242    /* picks the frame pictures for the screen */
#define FN_TEXT_WIDTH       0049468c    /* width of a string in a font */

/* Seafaring (seafaring.c) */
#define FN_MAP_LOAD         0041461d    /* loads the map of a new game from MAP_FILE */
#define FN_BUILDING_WINDOW  00455f8b    /* builds a building's window */
#define FN_ARCHIVE_LOAD     004810fb    /* loads a picture archive, file name in EAX */

/* The map chooser (maps.c) */
#define FN_MAP_CHOOSER       00451edc    /* builds the map chooser window of the free game */
#define FN_MAP_CHOOSER_EVENT 00452810    /* its events: BX the item, one stack argument */
#define FN_MAP_LIST          00452260    /* fills its list: EAX window, DL 0 own (worlds), 1 old, 2 new maps */
#define FN_WINDOW_BUTTON     0044decc    /* button for a window: EAX memory, EDX rectangle, EBX text, stack item and help text */
#define FN_WINDOW_ADD        004855c8    /* adds widget EDX to window EAX */

/* The productivity window (prodfix.c) */
#define FN_PROD_WINDOW      00463519    /* EAX the window, its vtable set: builds the rows of the productivity window */

/* The activity window (pointer.c, focus.c) */
#define FN_POINTER_TO       00445230    /* EAX the game window, EDX, EBX where its pointer goes, CX 1 to add its +0x98 to x */
#define FN_ACTIVITY_REFRESH 0045b3b1    /* EAX the activity window: moves it and gives it the buttons of another clicked spot */
#define FN_WINDOW_ACTIVATE  0048672c    /* EAX the game window, EDX one of its windows: makes it the active window, on top */

/* The music (shuffle.c) */
#define FN_MIDI_SONG        004140b0    /* AX song 1 to 14: stops the music and plays it as MIDI, for ever */

/* Return addresses that tell callers apart */
#define RET_STARTUP_MAX     0x41042fu   /* FN_RES_MAX after reading RES.DAT */
#define RET_MENU_MAX        0x460838u   /* FN_RES_MAX building the resolution menu */
#define RET_MENU_INFO       0x460864u   /* FN_TEXT for "Maximale Auflösung: %s" */

/* Data */
#define GAME_WINDOW_VTABLE  0x574fc8u
#define GAME_WINDOW         0x6167ecu   /* pointer: the game window being handled; a map view's events set their own */
#define MUSIC_MODE          0x5f7bd1u   /* word: 0 no music, 1 MIDI, 2 audio CD */
#define SONG_PLAYING        0x616a94u   /* byte: a MIDI song is loaded */
#define SONG_NUMBER         0x616a95u   /* word: that song */
#define SONG_SEQUENCE       0x616a9bu   /* pointer: its AIL sequence */
#define LANGUAGE            0x601154u   /* word: 1 German, else English */
#define SPEED               0x5f7862u   /* word: simulation steps per frame */
#define FIGURES             0x5fa9d4u   /* pointer: the figure records */
#define FIGURE_SIZE         0x5fa9d8u   /* dword: bytes per figure record (0x12) */
#define GAME_TIME           0x6011c0u   /* dword: simulation steps so far, 7.5 a second at speed 1 */
#define ROUTES              0x601c30u   /* the route list (pool) */
#define SHIPS               0x5faa38u   /* pointer: the ship records */
#define SHIP_SIZE           0x5faa3cu   /* dword: bytes per ship record (0xaa) */
#define REQUESTS            0x5fa9e8u   /* pointer: the request records */
#define REQUEST_SIZE        0x5fa9ecu   /* dword: bytes per request record (0xc) */
#define HARBOURS            0x5faa4cu   /* pointer: the harbour records */
#define HARBOUR_SIZE        0x5faa50u   /* dword: bytes per harbour record (0x103) */
#define TEXT_STYLES         0x5fc63au   /* 34 bytes per text style, font number first */
#define RES_BUTTONS         0x5fd704u   /* descriptors: 640, 800, 1024, then "Zurück" */
#define MASK_NAMES          0x5ff0e0u   /* 4 sizes x 3 names of 10 bytes, then msk12_1r */
#define RES_CHOICE          0x601196u   /* word: chosen resolution index 0-3 */
#define SHADE_TABLE         0x601176u   /* pointer: the darkening table object, 256 bytes at +6 (0x489535) */
#define PAUSED              0x6011acu   /* word: the game is paused */
#define SCREEN              0x618934u   /* screen object: int16 width at +4, height at +6 */
#define FRAME_SIZE          0x618a48u   /* byte: 0-3 for the 640/800/1024/1280 pictures */
#define FONTS               0x618a54u   /* font objects by number */

/* Game, map and graphics (seafaring.c) */
#define GAME_TYPE           0x5f7bb2u   /* word: 0 free game, 1 Roman campaign, 2 probably the world campaign */
#define MAP_FILE            0x5f7d09u   /* file name of the map being loaded */
#define MAP_TITLE           0x5f7dd5u   /* title of the map being played, 20 bytes; saved games keep it */
#define MAP_AREAS           0x601264u   /* 250 areas of 9 bytes: type (1 land, 2 water), x, y, size */
#define MAP_WIDTH           0x618a1cu   /* word: nodes per row */
#define MAP_HEIGHT          0x618a1au   /* word: rows */
#define LAYER_QUALITY       0x6189e8u   /* pointer: building quality per node (& 7 == 4: castle) */
#define LAYER_AREA          0x618a00u   /* pointer: area number per node */
#define LAYER_TERRAIN       0x618a14u   /* pointer: first terrain byte per node, 0x40 a harbour site */
#define GRAPHICS            0x601166u   /* pointer: the graphics object of the game, ship archive at +0x140 */
#define SHIP_GRAPHICS       0x60116eu   /* pointer: the ship archive, 0 when not loaded */
#define PICTURE_SET_Y       0x6011b4u   /* word: nonzero picks the Y set of pictures (BOOT_Y, MAP_n_Y) */
#define SHIP_FILE_Y         0x570540u   /* "DATA\BOOT_Y.LST" */
#define SHIP_FILE_Z         0x570550u   /* "DATA\BOOT_Z.LST" */

/* The map chooser (maps.c) */
#define OWN_MAPS_DIR        0x570ce7u   /* "worlds", the directory of the own maps */

#endif
