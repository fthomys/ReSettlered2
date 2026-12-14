/* Game addresses of the German S2.EXE 1.51
 * (sha256 9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392).
 *
 * The patches in patches/s2/ use these names, so the same code runs on
 * every build of the game that has a table like this one. Functions are 8
 * hex digits without 0x, as MOD_REPLACE, MOD_ORIGINAL and MOD_CALL take
 * them; everything else is a guest address. Other builds get their table
 * from this one with tools/addrmap.py (see docs/development.md). The
 * addresses in comments and docs are the ones in this file. */
#ifndef S2R_ADDR_H
#define S2R_ADDR_H

/* Functions */
#define FN_RES_MAX          004236f4    /* highest resolution index the memory allows */
#define FN_GAME_KEY         00443ffc    /* game window key handler */
#define FN_FILE_READ        004803eb    /* EAX file, EDX buffer, EBX size */
#define RET_HELP_READ       0x445245u   /* file read for the text help window */
#define GAME_KEY_TABLE      0x443e54u   /* game window jump table indexed by scancode - 2 */
#define FN_MAP_DRAW         00448b58    /* draws a map view */
#define FN_DRAW_FIGURE      0041b174    /* draws figure EAX at node pixel EBX, ECX; 3 stack arguments */
#define FN_SHIPS_HARBOUR_GONE 00440b57    /* EAX ship list, EDX harbour: resets the transport ships bound for it */
#define FN_MENU_INIT        0045e70d    /* EAX the menu window: sets it up and reads SAVE\MISSION.DAT into +0x10c */
#define FN_WORLD_OPEN       00417411    /* AL world mission (0..8): AX 1 if it may be played */
#define FN_POOL_LAST        00479bb0    /* EAX pool list: the highest index in use */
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
#define FN_MENU_BUTTONS     00460fab    /* adds buttons from descriptors */
#define FN_MENU_ADD         0046101f    /* adds a widget to a page */
#define FN_MENU_BACKGROUND  004610a9    /* loads a page's background */
#define FN_MENU_SHOW        00461338    /* switches a page to another number */
#define FN_RENDER_MAP       00477388    /* renders the landscape of a view */
#define FN_HEAP_ALLOC       0047f4f4    /* memory from the game's heap: EAX the heap, EDX bytes */
#define FN_WIDGET_ALLOC     0047fba4    /* memory for a widget */
#define FN_WINDOW_RUN       00486b80    /* one pass of a window loop: screen copies, pointer, events */
#define FN_WINDOW_QUEUE     00486f40    /* hands a window's event queue on */
#define FN_MASK_ROW         004875dc    /* row lookup of run-length bitmaps */
#define FN_PICTURE          0048efb5    /* picture by name from an archive */
#define FN_SET_VIDEO_MODE   00490c75    /* sets the VESA mode in DX (examples/mods/video-log) */
#define FN_FRAME_PICTURES   00491732    /* picks the frame pictures for the screen */
#define FN_TEXT_WIDTH       00494b7c    /* width of a string in a font */

/* Seafaring (seafaring.c) */
#define FN_MAP_LOAD         0041463d    /* loads the map of a new game from MAP_FILE */
#define FN_BUILDING_WINDOW  0045633b    /* builds a building's window */
#define FN_ARCHIVE_LOAD     004815eb    /* loads a picture archive, file name in EAX */

/* The map chooser (maps.c) */
#define FN_MAP_CHOOSER       004521e4    /* builds the map chooser window of the free game */
#define FN_MAP_CHOOSER_EVENT 00452bbc    /* its events: BX the item, one stack argument */
#define FN_MAP_LIST          004525bc    /* fills its list: EAX window, DL 0 own (worlds), 1 old, 2 new maps */
#define FN_WINDOW_BUTTON     0044e1d4    /* button for a window: EAX memory, EDX rectangle, EBX text, stack item and help text */
#define FN_WINDOW_ADD        00485ab8    /* adds widget EDX to window EAX */

/* The productivity window (prodfix.c) */
#define FN_PROD_WINDOW      004639d9    /* EAX the window, its vtable set: builds the rows of the productivity window */

/* The activity window (pointer.c, focus.c) */
#define FN_POINTER_TO       004454e4    /* EAX the game window, EDX, EBX where its pointer goes, CX 1 to add its +0x98 to x */
#define FN_ACTIVITY_REFRESH 0045b76f    /* EAX the activity window: moves it and gives it the buttons of another clicked spot */
#define FN_WINDOW_ACTIVATE  00486c1c    /* EAX the game window, EDX one of its windows: makes it the active window, on top */

/* The music (shuffle.c) */
#define FN_MIDI_SONG        004140ce    /* AX song 1 to 14: stops the music and plays it as MIDI, for ever */

/* Return addresses that tell callers apart */
#define RET_STARTUP_MAX     0x41042fu   /* FN_RES_MAX after reading RES.DAT */
#define RET_MENU_MAX        0x460d0cu   /* FN_RES_MAX building the resolution menu */
#define RET_MENU_INFO       0x460d38u   /* FN_TEXT for "Maximale Auflösung: %s" */

/* Data */
#define GAME_WINDOW_VTABLE  0x575010u
#define GAME_WINDOW         0x6168c0u   /* pointer: the game window being handled; a map view's events set their own */
#define MUSIC_MODE          0x5f7c99u   /* word: 0 no music, 1 MIDI, 2 audio CD */
#define SONG_PLAYING        0x616b6cu   /* byte: a MIDI song is loaded */
#define SONG_NUMBER         0x616b6du   /* word: that song */
#define SONG_SEQUENCE       0x616b73u   /* pointer: its AIL sequence */
#define LANGUAGE            0x5f7924u   /* word: 1 German, else English */
#define SPEED               0x5f7928u   /* word: simulation steps per frame */
#define FIGURES             0x5faa9cu   /* pointer: the figure records */
#define FIGURE_SIZE         0x5faaa0u   /* dword: bytes per figure record (0x12) */
#define GAME_TIME           0x601294u   /* dword: simulation steps so far, 7.5 a second at speed 1 */
#define ROUTES              0x601d04u   /* the route list (pool) */
#define SHIPS               0x5fab00u   /* pointer: the ship records */
#define SHIP_SIZE           0x5fab04u   /* dword: bytes per ship record (0xaa) */
#define REQUESTS            0x5faab0u   /* pointer: the request records */
#define REQUEST_SIZE        0x5faab4u   /* dword: bytes per request record (0xc) */
#define HARBOURS            0x5fab14u   /* pointer: the harbour records */
#define HARBOUR_SIZE        0x5fab18u   /* dword: bytes per harbour record (0x103) */
#define TEXT_STYLES         0x5fc702u   /* 34 bytes per text style, font number first */
#define RES_BUTTONS         0x5fd7ccu   /* descriptors: 640, 800, 1024, then "Zurück" */
#define MASK_NAMES          0x5ff1b8u   /* 4 sizes x 3 names of 10 bytes, then msk12_1r */
#define RES_CHOICE          0x60126cu   /* word: chosen resolution index 0-3 */
#define SHADE_TABLE         0x60124cu   /* pointer: the darkening table object, 256 bytes at +6 (0x489535) */
#define PAUSED              0x601282u   /* word: the game is paused */
#define SCREEN              0x618a0cu   /* screen object: int16 width at +4, height at +6 */
#define FRAME_SIZE          0x618b20u   /* byte: 0-3 for the 640/800/1024/1280 pictures */
#define FONTS               0x618b2cu   /* font objects by number */

/* Game, map and graphics (seafaring.c) */
#define GAME_TYPE           0x5f7c7au   /* word: 0 free game, 1 Roman campaign, 2 probably the world campaign */
#define MAP_FILE            0x5f7dd1u   /* file name of the map being loaded */
#define MAP_TITLE           0x5f7e9du   /* title of the map being played, 20 bytes; saved games keep it */
#define MAP_AREAS           0x601338u   /* 250 areas of 9 bytes: type (1 land, 2 water), x, y, size */
#define MAP_WIDTH           0x618af4u   /* word: nodes per row */
#define MAP_HEIGHT          0x618af2u   /* word: rows */
#define LAYER_QUALITY       0x618ac0u   /* pointer: building quality per node (& 7 == 4: castle) */
#define LAYER_AREA          0x618ad8u   /* pointer: area number per node */
#define LAYER_TERRAIN       0x618aecu   /* pointer: first terrain byte per node, 0x40 a harbour site */
#define GRAPHICS            0x60123cu   /* pointer: the graphics object of the game, ship archive at +0x140 */
#define SHIP_GRAPHICS       0x601244u   /* pointer: the ship archive, 0 when not loaded */
#define PICTURE_SET_Y       0x60128au   /* word: nonzero picks the Y set of pictures (BOOT_Y, MAP_n_Y) */
#define SHIP_FILE_Y         0x5705c7u   /* "DATA\BOOT_Y.LST" */
#define SHIP_FILE_Z         0x5705d7u   /* "DATA\BOOT_Z.LST" */

/* The map chooser (maps.c) */
#define OWN_MAPS_DIR        0x570cefu   /* "worlds", the directory of the own maps */

#endif
