# Notes on the game (German version 1.51)

What is known about `S2.EXE` 1.51, German, sha256
`9af818e837b1b34db72fe2e055e54f111a5258465d347915835488ad73051392`:
addresses, structures, formats and how the game's systems work.
Addresses are after relocation by 0x400000, as in `gen/code_*.c`,
`config/s2_v151.json` and `tools/peek.py`. The findings carry over to the
other builds, the numbers do not: see [The English build](#the-english-build),
[The GOG build](#the-gog-build) and `patches/s2/<version>/addr.h`.

A finding goes in once, in the section it belongs to, and is corrected
there when it turns out wrong. Not here: what our patches do (the code
and [patches.md](patches.md)), test runs, dates and history (git).

## Conventions of the code

- Watcom C++ with the register calling convention: arguments in EAX,
  EDX, EBX, ECX, then on the stack; result in EAX. Functions with fixed
  stack arguments remove them (`ret n`); printf-style ones leave that to
  the caller (`add esp, n`).
- Most functions save the registers they use, but not every argument
  register. Replacements should change only EAX.
- Objects start with a vtable pointer. Virtual calls look like
  `mov edi, [eax]; call [edi + n]`.
- `[0x616d4c]` heads a chain of records on the stack that the C++
  exception code walks; functions that construct objects link a local
  record into it on entry and restore the old head on exit.

## Startup and memory

| Address | What |
|---|---|
| 0x493c5c | Entry point |
| 0x4a888a | 256 `int386` stubs, 3 bytes each (`extra_entry_ranges`): Watcom calls them with `push stub; ret` |
| 0x4a9064 | Float formatting helper, only referenced as `mov edx, imm` (`extra_entries`) |
| 0x616d31 | Heap size in bytes, as `HEAP_MAX_SIZE` gave it |
| 0x616d2c | The heap object |
| 0x47f4f4 | Allocates from a heap: EAX the heap, EDX bytes; returns the block in EAX, throws "HEAP: Out of memory" when nothing fits |
| 0x47f620 | Frees: EAX the heap, EDX the block, EBX its size |
| 0x482424 | Gives a buffer object (EAX) EDX bytes: frees the block it holds (pointer at +9, size at +4, flag at +8), then allocates, so a new size does not leak the old block; the screen buffers come from it |

The game sizes its heap from the `HEAP_MAX_SIZE=` command line argument
(default 11 MB). Screen buffers come out of that heap. Running out throws
into the outer main loop's handler (see below), which ends the game, so
the runtime passes a heap for 6144x3840.

Measured on Linux with the German 1.51, menu, then a free game at
2560x1440: the game takes one 2560x1440 screen buffer (3,686,400 bytes)
and two of 3,590,976 bytes when it switches the display for the game, and
uses 14.5 MB of the heap at its fullest. The first Roman chapter at that
size needs the same. Below 16 MB of heap a free game at 2560x1440 ends
with the heap error. `HEAP.LOG` lists the heap's blocks at the error:
start, size, free bytes, the largest free block, and per block its
offset, neighbours and free and used bytes.

## Errors and exit codes

The game handles errors with Watcom's `setjmp` (0x491092) and `longjmp`
(0x4910c7). A handler records itself in a chain at 0x616d4c with a
`setjmp` buffer; 0x493570 throws to the innermost one and ends in
`longjmp`, which sets ESP back and returns behind the `setjmp` call.
There are two handlers:

| `setjmp` call | Lands at | What the handler does |
|---|---|---|
| 0x4100b7, the outer main loop | 0x4100bc | prints "OUTER MAIN LOOP ERROR: <message>!" and returns from the loop, so the game ends |
| 0x446641 | 0x446646 | shows a message window in the game and carries on |

A missing file is such an error: "CRITICAL ERROR: FILE::RESET: <path>!",
then the throw. The recompiled code resumes behind those calls (config
`setjmp`, `CALLR`, `rt_ret_mismatch`).

`main` returns what the outer main loop returns, and the C library passes
it to DOS as the exit code: 1 when the player quits and after an error, 2
when the main menu's "Intro" was chosen, 3 in a third case, probably
after a won campaign. `SIEDLER2.EXE`, the small DOS program `START.BAT`
runs, starts `S2.EXE` and acts on that code: it plays `VIDEO\INTRO.SMK`
(or `CREDITS.SMK`) with `SMACKPLY.EXE` from the CD or the game folder and
starts `S2.EXE` again. The game prints its two error lines to the DOS
console; a quit and an error both end with 1.

The German and the English (UK) installation leave the intro and the
credits picture `GFX\PICS2\CREDIT00.LBM` on the CD, which the game finds
through `SOURCE_PATH=D:\S2\` in `SETUP.INI`. GOG's folder has both. Without
the picture "Credits" threw into the outer handler and ended the game;
`patches/s2/cdfiles.c` lets the options page's picture (`SETUP013.LBM`)
stand in for it.

## Screen modes and the resolution menu

| Address | What |
|---|---|
| 0x60126c | Word: chosen index 0-3, saved as one digit in `SAVE\RES.DAT` |
| 0x410424 | Startup: reads the digit, then clamps with 0x4236f4 |
| 0x4236f4 | Highest index the memory allows: 0 up to 6 MB, 1 up to 6.5 MB, else 2. Never 3. |
| 0x413daa | Switches the display: index → VESA mode 0x101, 0x103, 0x105, 0x107 (jump table 0x413d9a) |
| 0x490b66 | Sets up the screen object in EAX for the mode in DX and makes it current (`[0x618a0c]`) |
| 0x490c75 | Sets the VESA mode in DX for the screen object in EAX |
| 0x490cfc | Mode → screen size. The 0x107 entry (`push 0x400` at 0x490d35, `mov ecx, 0x500` at 0x490d3a) reads `video_custom_h/w` through `runtime_imm`. |
| `[0x618a0c]` | Screen object: int16 width at +4, height at +6 |

The in-game resolution menu (Options, "Bildschirm-Auflösung im Spiel" in
the German texts):

| Address | What |
|---|---|
| 0x5fd7cc | Button descriptors, 20 bytes each: x, y, w, h (int16), text ID (int32), style (int16, 3 green, 1 red, 4 grey with grey letters, 0 grey with yellow ones, 7 bright green), item ID (int16), help text ID (int32). Entries: 640, 800, 1024, then "Zurück". |
| 0x460cb3 | Builds the page from those four descriptors: `0x47fba4(0x23)` allocates, `0x44e258(this, descriptor)` constructs, `0x46101f(page, widget)` adds. Then it disables the buttons above the 0x4236f4 limit and prints the memory line. |
| 0x45ee7a | Menu event handler: item ID in BX, `ret 4`. IDs are looked up in a word list at 0x45ed7a (43 entries), with the jump table at 0x45edce. |
| 0x2db6-0x2db9 | Resolution items for index 0-3 (0x2db9 has no button in the game). The case at 0x45f29c stores the index, writes `SAVE\RES.DAT` and returns to the options page (`0x461338(page, 4)`). |
| 0x2dba | Back ("Zurück") |
| 0x4508a8 | Text by ID in EAX; the high word picks the text table (`[0x601276]`, `[0x60127a]`, `[0x60127e]`) |
| 0xd4-0xd7 | Texts "640*480 Pixel" to "1280*1024 Pixel" in `DATA\TXT\ONGAME.GER` |
| 0x188 | Format of the line with the allocated bytes and the highest resolution ("... Bytes alloziert. Maximale Auflösung: %s") |

`patches/s2/resolution.c` adds buttons with item IDs from 0x3a00
(unused by the game) and maps them to item 0x2db9.

The match loop holds a 0x26-byte display manager object on the heap (global
pointer immediately before `RES_CHOICE`, e.g. `0x601192` in the GOG build,
and also kept on the outer loop's stack frame):

| Offset | Type | Meaning |
|---|---|---|
| +0x00 | ptr | Current screen object (`[SCREEN]`) |
| +0x04 | ptr | 256-entry palette object (0xa bytes) |
| +0x08, +0x0c | ptr | Colour cycler objects (0x1a bytes each, cycling palette indices 0xf0-0xf7 and 0xf8-0xfb) |
| +0x10 | dword | Last colour-cycle tick |
| +0x14, +0x18 | ptr | Player 1 and player 2 game windows (vtable `GAME_WINDOW_VTABLE`; +0x18 is 0 in single player) |
| +0x1c, +0x1e | word | Active window count (1 single player, 2 split screen) and last built count |
| +0x20, +0x22 | word | Requested and active resolution index (0-3; setting +0x22 to 0xffff forces a mode switch in 0x413daa) |
| +0x24 | word | Rebuild flag: when nonzero after a game window's loop (`FN_WINDOW_RUN`) returns 0, the outer loop tears down the game windows, switches the VESA mode, rebuilds the windows and resumes the match without losing game state |

`patches/s2/resolution.c` uses this flag (via `present.c`) for live mid-match
window resizes, validating all fields against the live `SCREEN` and game
window pointers before writing +0x20, +0x22 and +0x24.

## Menu pages

| Address | What |
|---|---|
| 0x45f8da | Builds a menu page (EAX page). The page number is the word at page +0xc8; jump table 0x45f8ae, 11 entries, numbers above 10 build nothing. Page 1 is the main menu (case 0x45fa3d), 4 the options, 5 the resolutions. |
| 0x461338 | Switches the menu in EAX to page EDX: sets +0xc8, removes the widgets (0x46103a), loads the background (0x4610a9), builds (0x45f8da), redraws (vtable +0x1c). The event handler calls it for buttons that change pages. |
| 0x4610a9 | Loads the background picture for the page number: 0xa for the main menu and unknown numbers, 0xd for pages 4 and 5, 0xf for 2 and 3 |
| 0x47fc90 | Fills a rectangle at EAX: int16 x (EDX), y (EBX), w (ECX), h (stack), `ret 4` |
| 0x47fba4 | Allocates EAX bytes for a widget; text widgets take 0x1a |
| 0x44f720 | Text widget from a text ID: EAX this, EDX rectangle, EBX text ID, ECX style, one stack argument, `ret 4` |
| 0x44fa70 | Text widget from a string: same, EBX the string (copied) |
| 0x494b7c | Width in pixels of the string in EDX for the text context in EAX (font at +4) |
| 0x46101f | Adds the widget in EDX to the page in EAX |
| 0x460fab | Adds buttons from EDX descriptors at EBX (main menu: 9 at 0x5fd6f0, options: 2 at 0x5fd7a4) |
| 0x44e258 | Button from a descriptor (EDX), 0x23 bytes; descriptor layout as at 0x5fd7cc |

The event handler 0x45ee7a returns 0 for items it handled. Text and item
IDs from 0x3a00 are free: `patches/s2/resolution.c` uses 0x3a00 up,
`patches/s2/options.c` 0x3b00 up (settings 0x3b10 up, patches 0x3b40 up,
their boxes 0x3b80 up and names 0x3ba0 up, 32 each; scroll buttons 0x3b09/0x3b0a), and `maps.c` 0x3c00 and
0x3c01, and page numbers from 12 (12 the ReSettlered II page, 13 the key
overview, 14 Patches, 15 Settings)
(`menu.h`). Texts are in code page 437 (ü 0x81, ö 0x94, ß 0xe1).

The text lookup 0x4508a8 (`FN_TEXT`) takes the ID's high word as the
file: 0 `DATA\TXT\ONGAME` (menus, help lines, window titles, table at
`[0x601276]`), 1 `NAMES` (jobs, players; `[0x60127a]`), 2 the loaded
campaign's letters (`MISS_*`, `[0x60127e]`); the low word is the index,
read by 0x4795fd, and an unknown one gives the empty string at
0x5fc6cc. The German files call the geologist "Gelehrter" (job 0x1xxxx,
"Gelehrten rufen", "Briefe der Gelehrten"); the letters use the word
for scholars too ("Unsere Gelehrten haben bereits einen Bauplan
entworfen", our scholars have drawn up a plan, MISS_002).

The main menu's nine buttons (descriptors at 0x5fd6f0) are 200 by 20
from x 60; only the first has its y (140), the game places the others 30
apart. Their texts are 0x155 to 0x15b, the last one, red (style 1), is
"Programm verlassen" ("Quit program" in the English build). The
English main menu draws "The Settlers II Gold Edition" as text above the
buttons, since its background has no logo; the German one has the logo
in the picture.

On the main menu, text 0x163 ("© BlueByte 1997 - Deutsch - V1.51") is a
text widget at x 0, y 460, 270 wide, style 0. Text 0x164, the date line
("Datiert am: %s - %s"), is formatted with the build time and date at 0x571045 and
0x57104e and shown at x 420. Text widgets centre their text in the
rectangle (draw method 0x44fb50); the width comes from 0x494b7c, which
adds up the glyph widths of the style's font (style table 0x5fc702, 34
bytes per style, font number first; fonts at 0x618b2c).
`patches/s2/name.c` adds "ReSettlered II - Linux x86-64 - <version>" at y 440
with a rectangle exactly as wide as the text, starting where the copyright
text starts.

## Game loop and speed

| Address | What |
|---|---|
| 0x410a3f | Main loop: works out the simulation steps due since the last frame (at most 8) and calls 0x4148f5; with the speed factor above 5 it asks for 1 |
| 0x4148f5 | Unless paused (`[0x601282]`), calls the simulation 0x4271fb `[0x5f7928]` times with that step count |
| 0x4271fb | Simulation: EDX steps; each one increments the game time `[0x601294]` and the cycle `[0x5faa98]` (0 to 0x2cff) and runs the subsystems on their periods |
| 0x5f7928 | Word: speed factor, 1 normally. The map view (0x448bdd) draws a marker while it is above 1. |
| 0x601294 | Game time, 7.5 per second at normal speed; 14400 and 28800 trigger the "not saved for 30/60 minutes" letters (against `[0x6011bc]`) |
| 0x618a84 | 60 Hz tick, incremented by the AIL timer callback 0x47a788 (through 0x492372); the menus time things with it |
| 0x5fc384 | The cheat code as scan codes, newest first: "winter". Typing it toggles `[0x601288]`. |

The language is the word at 0x5f7924: 1 for German (`.GER` text files,
`KEYS.GER`), anything else English (0x415a84, 0x445996).

In the original, V toggles the speed factor between 1 and 2; with the
cheat on, Alt+1 to Alt+6 set 1, 2, 5, 10, 25 and 100.

The game draws as often as it is let: capped at 60 and at 240 it made 60
and 239 frames a second, and the game time went on at 7.5 a second both
times, so more frames do not speed the game up. Without scrolling, only 15 of 120 frames
(60 cap) and 15 of 480 (240 cap) differed from the one before: the map
changes 7.5 times a second, once per simulation step, so figures move in
steps of a whole step, whatever the frame rate. Frames above 60 only make
the pointer and scrolling smoother.
`patches/s2/speed.c` makes V step through 1, 2 and 4.

## Figures on the map

| Address | What |
|---|---|
| `[0x5faa9c]`, `[0x5faaa0]` | The figure records and their size (0x12): +0 bits 0-2 owner (7: ship, animal and others by +1), bits 3-5 state, 0x40 walking an edge, 0 a free record; +1 job or kind; +2/+4 node x, y (or 0xffff and the next figure at the node); +7 how much of the edge is still to go, out of 256; +8 bits 5-7 direction (0 E, 1 SE, 2 SW, 3 W, 4 NW, 5 NE), bits 0-4 speed |
| 0x433148 | Once per simulation step for each walking figure: +7 loses the speed (settlers 14, ships 16), and at 0 bit 0x40 goes off. A figure starting an edge is put on the node it walks to, with +7 = 256 - speed. |
| 0x41b174 | Draws figure EAX at the node pixel EBX, ECX (three stack arguments, `ret 0xc`): offset from the node towards where it came from = per-direction vector (table 0x41b15c, 0x41b144 for owner 7) times +7 / 256, plus the height difference to that node times +7 / 256. The legs' picture comes from the word 0x601236 (0 to 7), which advances once a step. |
| 0x449584 | Once per main loop pass (each presented frame): sets +0x39 of every map view, so the map is drawn anew every frame; it only looks the same because the data changes once a step |

The map is drawn every frame, so a patch can move figures between steps
by drawing them with +7 between its value a step ago and now.

## The frame around the map

| Address | What |
|---|---|
| 0x491732 | Sets the picture size index `[0x618b20]` from the screen width (640, 800, 1024, 1280 → 0-3; any other width leaves it alone) and loads the frame pieces |
| 0x5ff24e | Frame pieces, 17 bytes each: picture pointer (+0), x (+0xd), y (+0xf). 0-3 corner statues, 4 the toolbar, 5 and 6 vary with the size index and are taller than the screen minus the border, probably the split screen divider. |
| 0x5ff1b8 | Mask picture names, 10 bytes each: `msk_6_1`, `msk_6_2l`, `msk_6_2r`, `msk_8_*`, `msk10_*`, `msk12_1l`, `msk12_2l`, `msk12_2r`, then `msk12_1r` at 0x5ff230. `_1` is the single view, `_2l`/`_2r` split screen. The 1280 frame is two masks because of the 64 KB limit below. |
| `[0x618b18]` | The archive the pictures come from |
| 0x48efb5 | Picture by name: archive in EAX, name in EDX. Loaded pictures stay cached in the archive. |
| 0x48f043 | Releases a picture, found by pointer in the archive. Pointers it does not know are ignored. |
| 0x48b770 | Builds the map window's frame: loads the mask into `[window+0x9c]` (and the 1280 right half into `[window+0xa0]`) |
| 0x48c6e0 | Draws the window, the mask through vtable slot +0x2c |
| 0x48c69c | Window destructor, releases the mask |

Pictures of class vtable 0x5cbd14 are run-length coded:

- Picture object, 24 bytes: +0 vtable, +4/+6 position, +8/+10 width and
  height, +12 pointer to a data object.
- Data object (vtable 0x5e7960), 24 bytes: +4 length, +9 pointer to the
  data (`[this+9]` is what vtable slot +0x20 returns).
- Data: `height` 16-bit row offsets from the data start, then the rows.
  A row is (count of drawn pixels ≤ 254, the pixels, count of transparent
  pixels), repeated, ending with 0xFF where the next drawn count would be.
- 0x4875dc (vtable slot +0x28) finds a row through the offset table. The
  blitter 0x550081 then reads the following rows in sequence. Offsets are
  16 bits, which limits a picture to about 64 KB.

`patches/s2/frame.c` builds masks for other sizes and replaces
0x4875dc for them with a 32-bit row table.

## The map view

| Address | What |
|---|---|
| 0x5b496c | Vtable of the map view window; slot +0x14 draws it, +0x20 handles its events |
| 0x448b58 | Draws the map view (EAX window): if the word at +0x39 is set, renders through 0x477388 and clears it; then draws some icons on the buffer; 0x48e43c copies it out |
| 0x477388 | Renders the landscape for a view object (EAX): 0x477611, then 0x47743a (0x477b48, then slots +0xc and +0x10 of the object at view+0x50) |
| 0x448cd0 | Map view events: EAX window, ECX event, BX type 1-9, `ret 4`. Types 1, 2 and 8 read the pointer's screen position at event +0x11/+0x13; 4 and 5 are the right button (drag scrolling). |
| 0x4494ac | Screen position → window position (subtracts the window's and its parent's position), then map position |

Window fields: +4 position and size (int16 x, y, w, h; 12, 12, W-24,
H-24), +0xc parent (the frame window; parent +0x9b is 0 in single player, 1
for left and 2 for right in split screen), +0x1b the buffer's bitmap, +0x1f
the view object, +0x29/+0x2d scroll position in map pixels, +0x39 render
flag.

The bitmap object (vtable 0x589a64, 0x27 bytes) holds its clipping rectangle
at +0x04/+0x06/+0x08/+0x0a, bitmap rectangle at +0x0c/+0x0e/+0x10/+0x12,
pixel data object at +0x14 (vtable 0x5e7960, 0x18 bytes, length at +4, data
pointer at +9), row pitch at +0x18, flags at +0x1e and origin at +0x23/+0x25:
the map is rendered into its own 8-bit buffer of the view's size.

The view object at `[window + 0x1f]` passed to `FN_RENDER_MAP` (0x477388)
holds:

| Offset | Type | Meaning |
|---|---|---|
| +0x04, +0x08 | dword | Rendered scroll origin (read by map click mapping 0x4494ac) |
| +0x1c, +0x1e | word | Internal terrain scrolling ring-buffer origin |
| +0x22..+0x28, +0x2a | rect, ptr | Terrain ring-buffer rectangle and bitmap pointer |
| +0x2e..+0x34, +0x36 | rect, ptr | Output rectangle and bitmap pointer |
| +0x3a..+0x40, +0x42 | rect, ptr | View rectangle (+0x3e/+0x40 width/height read by clicks and minimap jumps) and output bitmap pointer |
| +0x46 | dword | Output pixel area (`w * h`) |
| +0x4f | byte | Full-redraw flag (forces a full terrain render into the ring buffer) |

Across the three landscape palettes (`PAL5` Greenland, `PAL6` Wasteland,
`PAL7` Winter), palette index 0xFE is magenta (255, 0, 143) in `PAL5` and
`PAL7`, so no picture shown on every landscape uses it, but a dark brown of
the terrain in `PAL6`, which the minimap shows too. Index 0xFC is black in
all three, like 0x00 and 0x93, and the interface pictures use it: button
edges, toolbar icons, the markers on the map. Out-of-band terrain updates
(building or upgrading roads, lifting fog of war, border changes) call
the view's partial-redraw helper (`0x47700f` in GOG) from `0x4492f4` and
`0x449468` outside `FN_RENDER_MAP`, drawing directly into `[view + 0x2a]` at
ring offset `+0x1c/+0x1e`. `patches/s2/zoom.c` either enlarges part of the
map buffer in place after 0x477388 or (in single player with `map_scale` set
independently of the UI) installs larger `mod_alloc` terrain and output
bitmaps on the view object for the duration of the match (restoring the
original pointers via `zoom_restore_view()` before window teardown or when
returning to Match UI), clears the UI map bitmap with 0xFE as a transparency
key, composites the high-resolution map behind the UI in SDL, and translates
mouse event positions back.

The pause (0x446c64 on, 0x446ccc off, the word `[0x601282]`) adds a widget
to each game window through 0x44691c and keeps it at game window +0x496: a
0x1a-byte widget (0x44f720, vtable 0x5bcbfc) over the whole window with
flags 4, whose background (0x44f4dc) sends every pixel under it twice
through the darkening table (0x489535 with `[0x60124c]`, the table's 256
bytes at +6). Open windows are not darkened. 0x44699c removes the widget.

### Map views besides the main one

| Address | What |
|---|---|
| 0x4489a8 | Map view constructor: EAX the 0x3d-byte object, EDX its rectangle, BX a mode stored at +0x27, CX a word stored at +0x25; 0x448a20 does the rest |
| 0x44a170 | Map view destructor (vtable slot 0) |
| 0x443a58 | Game window constructor (vtable 0x575010, set by its three callers at 0x4133ea, 0x41362b and 0x413863): its map view goes to +0xd9 with mode 0 and +0x25 = 1 |
| 0x4499bc | Observation window ("Beobachtungsfenster", frame window vtable 0x5b4904, method +0x60): creates its map view at +0x6f with mode = word +0x6b and +0x25 = 0 |
| 0x458c1c | A dialog with two 40×40 map views (mode 2) at +0x73 and +0x77; which dialog is not known yet |

The observation window opens from the action window's magnifier tab (left
button). Its frame window measured 262×192 at 1360×768 and its map view
240×160 at (11, 21) inside it. The game draws that view enlarged (about
twice the main view) and its own magnifier button enlarges it further.
Window fields +4/+6/+8/+0xa are x, y, w, h relative to the parent at +0xc.

`zoom.c` treats a map view as the main one only if its parent has vtable
0x575010 and holds it at +0xd9; all others are drawn as the game draws
them.

## Input

| Address | What |
|---|---|
| 0x61784f | Mouse object; the pointer position (int16 x, y) is at +0x16 = 0x617865 (`mouse_xy`) |
| 0x6178c2 | The second mouse object, for the second player of the split screen; a game window with byte +0x87 set uses it |
| 0x4454b0 | Game window EAX: its pointer's position into the words at EDX and EBX |
| 0x4454e4 | Game window EAX: puts its pointer at EDX, EBX (CX 1 adds the window's word +0x98 to x) through 0x484346, which writes the mouse object's +0x16 and keeps the point inside the rectangle at +0x1e. Only the activity window calls it (`FN_POINTER_TO`, GOG 0x445230) |

The game's `int 33h` event handler moves the pointer one pixel per mickey
from SI/DI. Map scrolling with the right button moves about three times
the mickeys; `--scroll-speed 33` makes it 1:1.

The activity window ("Aktionsfenster", English "Activity window", opened
by a left click on the land) moves the pointer itself. 0x45b5d9 builds
it: notes the pointer at +0xd3/+0xd5 (0x4454b0) and sets +0xd1, adds the
buttons (0x45b846 leaves the one for the pointer in 0x616924) and puts
the pointer on the middle of that button with 0x4454e4. 0x45b6ca puts it
back on the noted spot when the window closes. The game window keeps the
kind of window open at +0xe7 (1 the activity window) and the window at
+0xed. A left click on the land while it is open (0x448e47 in the map
view's events) closes it if the spot is the same (0x444c84); on another
spot 0x444ca8 refreshes the activity window with 0x45b76f
(`FN_ACTIVITY_REFRESH`, GOG 0x45b3b1), which gives it the new spot's
buttons, moves it there, notes the pointer again and puts it on the
button again. Nothing else calls the refresh. Under DOS the moves held.
With a host pointer the game cannot move, the drawn pointer jumps onto the
button and back at the next mouse movement; `patches/s2/pointer.c` skips
all three moves.

### The active window

The game window holds its open windows and hands them the input. A
window's events arrive at vtable +0x20: EAX the window, EDX the game
window, BX the type, ECX the event, one stack argument.

| Address | What |
|---|---|
| game window +0x40 | List of its open windows: +8 the first node, +4 the last, +0x10 the count; a node (0xc bytes, 0x48109f appends one) holds the window at +0, the next node at +4 and the one before at +8. A window's position counts from its parent's (+0xc), its size is at +8/+0xa |
| game window +0x88 | The active window; the game window itself when none is |
| 0x486718 | Opens window EDX in game window EAX: into the list, then active through 0x486c1c. 0x444a78 opens the activity window with it |
| 0x48674c | Closes window EDX: out of the list and into the queue at +0x55, which 0x486f40 empties. If it was active, the top window left becomes active, else the game window |
| 0x486c1c | Makes window EDX of game window EAX active (`FN_WINDOW_ACTIVATE`, English 0x486bec, GOG 0x48672c): the old one gets vtable +0x48 with 1 and event 0x10, the new one +0x48 with 2, the top place in the list and event 0xf. An active window's title bar is drawn darker |
| 0x486c9c | Mouse events of the game window, flags in the event's byte +4. Movement (4) goes as type 1 to the active window only. A press (8 left, 0x10 right) makes the top window under the pointer active, or the game window when none is there, and sends it type 2 or 4. Releases (0x20, 0x40) go to the active window as types 3 and 5 |
| 0x486ed8 | Keys go to the active window as type 0xb. An active activity window lets them through to the game (seen with Space) |
| 0x6168c0 | The game window being handled (`GAME_WINDOW`); the map view's events set it at 0x448d04 |

Only the active window gets mouse movements, so only it lights up the
button under the pointer and names it in its bottom line. A click on the
land makes the game window active. Opening the activity window makes that
one active, but the refresh for another spot does not: the moved window
names nothing until it is clicked (`patches/s2/focus.c` activates it).

| Address | What |
|---|---|
| 0x443ffc | Keys in the game window: EAX the window, EDX the event. Key code at +0xa (set 1 scan codes, bit 7 on release; the arrows arrive as 0x66 up, 0x68 left, 0x69 right, 0x6b down), modifiers at +0xb (the cheat's speed keys need a bit of 0x30, presumably Alt). Jump table 0x443e54 indexed by code - 2. Always returns 0 after 0x486f40. |
| 0x4491ac | Scrolls the map view in EAX by EDX, EBX map pixels; right-drag and the arrow keys (96 pixels per press) use it |
| map window +0x23 | Right-drag flag: event type 4 (right button down) of 0x448cd0 sets it after 0x449490, type 5 clears it; while it is set the game scrolls by the mickeys. The game holds its pointer still while the right button is down, with the flag cleared too. `zoom.c` clears it after type 4 when the map is grabbed instead, and `camera.c` follows the host pointer. |
| game window +0xd9 | Its map view |

Keys the original game window uses: 1 to 6 with Alt (speed, with the cheat),
Q, Y/Z, I, P, S (building status), H, L, C, V, B, N, M, Space, F1, F2,
F6 to F12, the arrows, End, Page Down and keypad 5.

## Seafaring

The game has harbours, ships and expeditions, but a free game never gets
them. The German README says harbours exist only in chapters 4, 6, 8 and 9
of the Roman campaign and that the editor cannot place harbour sites
(memory for the graphics, and the harbour logic only works up to some
number of islands). What decides it, as found in the code and tested in a
free game:

| What | Where | Gate |
|---|---|---|
| Harbour sites | the map: bit 0x40 of a node's first terrain byte (WLD block 1) | Only `MISS203.WLD` (IV, 13 sites), `MISS205.WLD` (VI, 15) and `MISS207.WLD` (VIII, 8) have any; no map in `MAPS2`-`MAPS4` does |
| Ship graphics | 0x416518 loads `DATA\BOOT_Y.LST` or `BOOT_Z.LST` into `[0x601244]` | only if the game type is 1 |
| Shipyard's ships/boats button ("Schiffe/Boote") | building window 0x45633b, building type 0x10 (shipyard) | only if the game type is 1; without it the shipyard builds boats only |
| Harbour building in the build menu | action window, large buildings | no game type check: offered at a flagged castle site next to water (an inland flagged site shows the anchor symbol but offers no harbour) |
| Expedition button | building window, building type 0x17 (harbour) | no game type check |

The game type is the word 0x5f7c7a, set by the menus (0x45f515 sets 0,
0x45f600 sets 1, 0x45f39d sets 2): 0 for a free game (measured), 1 for the
Roman campaign (the type ships are loaded for), 2 presumably the world
campaign. 0x5f7c7c is the mission number (0xffff in a free game) and picks
`DATA\MIS%dBOBS.LST`. The game's message list draws "a ship is ready" ("Ein Schiff ist
fertig") with a picture from `[0x601244]` (0x466a5d), so ships without the
graphics would crash it; the map draws ships from a table at `[0x5fab00]`
with records of `[0x5fab04]` bytes (0x41b174).

Other game type 1 checks belong to the campaign: allowed buildings per
mission (0x45ae9a, table 0x601d58 + 0x2745 per player), the "Mission"
button (0x465c7b, text 0x1ed), mission objectives (0x43e431, 0x44037d),
the HQ picture of a mission (0x41a562).

Tested in a free game (game type 0) with the chapter IV map in place of
`KARTE01.WLD` and the ship graphics loaded: the anchor symbols show at the
harbour sites, and at a coastal one the large buildings tab offers the
harbour as a fifth building.

How the game checks a harbour site: the action window's list of
buildings (0x45adf1) offers type 0x17 when 0x419b1d sees the mark at the
clicked node; with the large tab that needs a castle site. It does not
look for water, so a mark inland offers a harbour no ship can reach. The
anchor symbol shows wherever a castle site has the mark. The building
quality is recomputed when the game starts (a site next to the HQ's
territory can drop from castle to flag), so a mark on a site that is no
castle any more stays unused.

The map's layers after loading, all `width * height` bytes, one per
node (pointers set by 0x492ea1 from the map object, block i of the WLD
file at +0xc + 4i): 0x618ae8 heights (block 0), 0x618aec first terrain
(1), 0x618acc second terrain (2), 0x618ac0 building quality (8),
0x618ad8 area numbers (13); width word 0x618af4, height 0x618af2. The
header's area table (250 entries of 9 bytes: type 1 land or 2 water, x,
y, size in nodes) is at 0x601338, the file name of the map being loaded
at 0x5f7dd1. The 250 areas are the island limit the README mentions; the
editor computes them, so every map has them.

The 36 campaign sites share a pattern: castle site, all six neighbours
in land areas, nodes of a water area two steps away (1 to 8 of them).
`patches/s2/seafaring.c` generates sites by that rule (water area of at
least 300 nodes, at least 2 such nodes, 10 nodes apart, at most 32); it
finds 33 of the 36 campaign sites. Node neighbours: odd rows sit half a
node to the right, so for (x, y) they are (x±1, y) and (x-1+o, y±1),
(x+o, y±1) with o = y & 1. Maps wrap at the edges.

GOG's build loads the ship pictures inline in the graphics object's
constructor (0x415a5c there) instead of through 0x416518, so
`seafaring.c` loads them itself the way the game does: the archive loader 0x4815eb with
`DATA\BOOT_Z.LST` (or `BOOT_Y` when the word 0x60128a is set) into
0x601244 and the graphics object (0x60123c) +0x140, which the game frees
when the game ends. The free game's own map list reads headers
with 0x415660; the game loads a map as an archive of blocks with
0x41463d (`[0x601230]`).

### Ship transport

Read from the code, not confirmed in play. Players
report that ships bring nothing to islands, that figures vanish from
storehouses and that it gets worse with more ships. The code has no
limit of 6 ships (the ship window, 0x46891d, takes text 0x100c8 + index
for the first 39, then "%s %d").

The game keeps its objects in pools: base pointer, record size, 16-bit
count, set up by 0x4798c8.

| Pool | Record | What |
|---|---|---|
| `[0x5fab00]`, list `[0x601d00]` | 0xaa | Ship: +0 state (bits 0-2: 1 free, 2 sailing, 3 idle) and mission (bits 3-5: 0x08 transport, 0x18 expedition, 0x20 to an anchorage), +1 owner, +2 figure, +4 target harbour (or expedition x, y), +8 route, +0xa 31 words of wares, +0x48 30 words of figures, +0x97/+0x98 their counts, +0x99 the water area it sails in, +0xa8 serial number. Cargo is counts only: a figure on board has no link to the building that asked for it. |
| `[0x5fab14]`, list `[0x601ce8]` | 0x103 | Harbour: +0 building, +2 31 words of wares wanted on its island, +0x40 30 words of figures wanted, +0x7c/+0xba what it ordered by land, +0xf6 owner, +0xf7..+0xfc up to six water areas, +0xfd waiting age, +0xfe..+0x102 the expedition. Freed: +0 = 0xffff. |
| `[0x5faab0]`, list `[0x601cd8]` | 0xc | Request: +3 state (3 assigned), +5 ware or job, +8 the harbour it waits at (0xffff none). |
| `[0x5faac4]`, list `[0x601d04]` | 0x24 | Routes, at most 2000, shared by ships and figures walking off the roads. |

| Address | What |
|---|---|
| 0x44153c | Ship tick. 0x44105f: an idle ship; 0x4413db: arrival (unload 0x440ae7, choose the next harbour, load, sail) |
| 0x442e96 | Chooses the next harbour: per pair, the sum over wares and jobs of weight times min(stock at the source, want at the target), both ways, plus the waiting age, plus 1000 for an expedition |
| 0x4431ad, 0x4430f4 | Loads at most 40. A ware's amount is want at the target times stock divided by the want of all the owner's harbours, rounded down, less what the source wants itself |
| 0x43c124, 0x43c2fc | Source search for a ware or a figure; with no source but a harbour on the way, the request waits at the harbour and its want goes up by one (0x442b7b, 0x442b95) |
| 0x443685 | Every 100 ticks: orders by land what no other connected harbour has in stock |
| 0x440b57 | A harbour destroyed: resets its ships and requests (0x443541) |

What follows from that, each to be confirmed in play:
(`patches/s2/shipfix.c` fixes the first, third and fifth.)

- Choosing and loading disagree. A trip scores with min(stock, want),
  the load rounds down (1 ware for 2 wanting harbours is 0) and holds back
  what the source wants, so a ship can sail empty between the same two
  harbours for ever. 0x443685 orders nothing by land while another harbour
  has even one of the ware, so nothing breaks the loop.
- Neither choice nor load counts what the target has or what is already
  at sea, so every ship loads the full want again. A soldier request adds
  want to all five ranks (0x442b95 loops over jobs 0x16 to 0x1a), and each
  rank is ordered by land.
- Rebuilding a road (0x4289fc) deletes its unassigned carrier requests at
  0x429143 and 0x4291ed without taking their want off the harbour, so on
  an island its harbour keeps asking for carriers.
- 0x44105f (route at 0x4411ea) and 0x4412c3 (route at 0x4412de) leave a
  route unfreed on an early return.
- 0x440b57 resets only ships on mission 0x08. A ship on its way to the
  destroyed harbour's anchorage (0x20) keeps the freed harbour in +4 and
  later reads building 0xffff.
- The shipwright (0x438927 to 0x43893b) creates a ship with 0x4418d5 even
  when its shipyard (figure +0xe) is gone, which would explain boats from
  a destroyed shipyard.

### Campaign progress

`SAVEMISSION.DAT` holds the Roman campaign's progress as text, a
character per chapter, `1` for open: `1100000000` at first (then CR LF
and an end-of-file byte). The menu window's setup 0x45e70d reads 30 bytes
of it into the window at +0x10c; the chooser's page (in the builder
0x45f8da, from 0x460eb5) makes ten buttons from the table 0x5fd858 and
greys out (0x44e1a4) each whose character is not `1`. Finishing a chapter
(0x4322f6) reads the file again, sets `1` for the chapters the mission
record names at +0x13 (up to three) and writes it back. The world campaign
has `SAVEMISSION2.DAT`. It keeps a word per land at 0x601c78 (19 bytes read
from the file by 0x41726e, written by 0x417331; 0x4173cf marks the land
[0x5f7eb1] won), and 0x417411 (AL the land, 0 to 8) says whether a land may
be played: won, the first one, or next to a won one by the table at
0x5f9bf4 (0x3f bytes a land); the world map uses it for clicks (0x45ecbd)
and to grey out lands (0x462335). `patches/s2/unlock.c` opens every chapter by
setting the window's copy before each page is built. With
"World campaign: all lands open" 0x417411 answers yes for every land.

## Files the game writes

| Path | When |
|---|---|
| `SAVE\` | saved games (slots `*900.DAT` and up: `WORLD`, `TRANS`, `COMPY`, `CONTI`, `CNTRL`, `DESKT`, `MAILS`), `DIR.DAT`, `MISSION.DAT` (campaign progress; the game stops at start without it), `RES.DAT` (resolution digit), `S2R_RES.TXT` (ours) |
| `DATA\REMAP.DAT` | created anew at every start, not read before |
| `HEAP.LOG`, `SYSTEM.LOG` | in the root, on errors |

The configs list these under `user_data`, and `runtime/userdata.c` keeps
them in the player's data folder.

## The map chooser

The free game's scenario button ("Szenario") opens a window (0x4521e4, built by the
page builder at 0x460980; it is `this` in EAX and the function returns
no window) with three buttons that fill its list through 0x4525bc
(EAX window, DL section):

| Button | Item | Text | Section | Pattern and directory |
|---|---|---|---|---|
| Own ("Eigene") | 0x320a | 0x23f | 0 | `*.swd` in `worlds` (0x570ce9, 0x570cef) |
| Old ("Alte") | 0x320b | 0x240 | 1 | `*.wld` in `data\maps3` |
| New ("Neue") | 0x320c | 0x241 | 2 | `*.wld` in `data\maps4` (the default) |

Ok is 0x3206 (text 0x17e), Back 0x3207 (0x17f). 0x4525bc copies the
pattern to window +0x77 and the directory to +0x187, which the window
keeps to build the map's path. Buttons sit at x 0x72, from y 0x19 in
steps of 0x16, 0x53 by 0x14; they are made with 0x44e1d4 (EAX memory of
0x23 bytes, EDX rectangle, EBX text, ECX 0, stack item and help text,
`ret 8`) and added with 0x485ab8 (EAX window, EDX widget). The events go
to 0x452bbc (vtable 0x5cbcd0, BX item, `ret 4`), which hands items it does
not know to its base class. `.swd` and `.wld` are the same format.

Ok sits at x 0x72, y 0x85, 0x53 by 0x1e, so below "New" there is room
for one button at the game's size, or for two at 0x13 pixels high with
the game's two-pixel gaps.

The window shows the width and height from the map's header (offsets 30
and 32), the game plays the size of the map data. A map whose header
disagrees (LAVALND1 from Die Siedler DS says 32 wide and is 128) is
listed with the wrong size and plays fine.

`patches/s2/maps.c` adds a button that runs section 0 with "worlds"
replaced by "RSMAPS" for the call; the runtime mounts `maps/` next to the
program as `RSMAPS` (`dos_mount`). When the data folder's `dsmaps/` holds
maps, a second one, "Siedler DS", does the same with `DSMAPS`, and both
become 0x13 high.

The DOS directory search (`runtime/dos.c`) sees only 8.3 names, as DOS
does, so a map called `4FUERSTEN.SWD` is not listed. Since the list
stays empty, and Ok starts the preselected default map ("Der Ring").

## The map being played

The game state keeps the map's header fields from the file: width at
0x5f7e99, height at 0x5f7e9b and the 20-byte title at 0x5f7e9d (code
page 437, padded with spaces or zeros), next to the game type (0x5f7c7a)
and the file name (0x5f7dd1). A saved game's `CNTRL<slot>.DAT` holds
the same width, height and title (the title at file offset 0x22d, which
puts the start of that block at 0x5f7c70), so a loaded game has them
too. The map chooser keeps its own copy of the chosen map's header at
0x601298 (title, width, height, landscape, players, author).
`patches/s2/discord.c` reads the title at 0x5f7e9d (MAP_TITLE).

## Die Siedler DS

The Nintendo DS version (cartridge title "THE SETTLERS", code AUZP for
the European one) is the PC game ported, and its NitroFS file system
holds the PC's `DATA` tree, unpacked: `data/maps`, `maps2`, `maps3`,
`maps4`, `missions`, `txt`, and so on. The NDS header gives the name
table at 0x40 and the allocation table at 0x48.

| Folder | Content |
|---|---|
| `data/maps` | MISS200 to MISS209, the same bytes as the PC's |
| `data/maps2` | the world campaign, six maps cut down (Europa 144×144 instead of 224×224), Grönland's title without the umlaut |
| `data/maps3`, `maps4` | 11 and 10 of the PC's 18 and 12; AKARTE08 has the header shift of the PC file repaired, AKARTE15 small terrain edits |
| `data/worlds` | 73 `.swd` maps, most made by players and credited by name |
| `data/flodder` | 34 `.swd` maps by "Flodder" |

None of the 107 `.swd` maps is in any PC version (INSEL.SWD and
INSEL4.SWD are the same map). They are in the PC format: the
WORLD_V1.0 header, the area table, the 14 blocks and the record list at
the end, every terrain, object, animal and resource value one the PC maps
use too. Only the heights go higher, up to 50 where the PC maps stop at
41, which the game draws and plays. One map has a name longer than 8.3
and one a header that disagrees with its data (see above); none has
harbour sites. With "Seafaring in free games" on, 90 of them get sites;
that count comes from the map files with the rule from
[Seafaring](#seafaring), and the game computes the castle sites again at
the start, so in play a few may differ. `--ds-maps` (`runtime/dsmaps.c`)
takes the maps from a cartridge image.

The DS version's music is not the PC's: `data/music` holds two recorded
pieces, `menu.wav` (1:46) and `game.wav` (2:19), RIFF WAV with plain PCM,
11025 Hz, mono, 16 bit. `data/sounddat/SOUND.LST` holds the sound effects;
there are no songs in XMIDI.

## Music

| Address | What |
|---|---|
| 0x5f7c99 | Word: 0 no music, 1 MIDI, 2 audio CD (`MUSIC_MODE`) |
| 0x5f7c9b | Word: the song or CD track chosen |
| 0x4140ce | Plays song AX as MIDI (`FN_MIDI_SONG`, GOG 0x4140b0): sets the two words, then 0x47b08a with 0 and with the song. 0x4140c9 is the same for song 1, called at startup |
| 0x47b08a | Starts song AX, 0 stops: loads `DATA\SOUNDDAT\SNG\SNG_%4.4d.DAT` (0x47a79e), then `AIL_init_sequence`, `AIL_start_sequence`, volume 127 and `AIL_set_sequence_loop_count` (0x49a885) with 0, for ever. Does nothing if the song already plays |
| 0x616b6c, 0x616b6d, 0x616b73 | Byte: a song is loaded; word: its number; pointer: its AIL sequence |
| AIL sequence +4, +0x2c | Status and loop count. At the end of the song (meta event 0x2f, 0x4a4ee8) a count of 0 starts it again; otherwise the count goes down, and at 0 the sequence stops, the status becomes 2 (done) and the count 1 |
| AIL sequence +0x74, +0x84 | Four loops inside a song: where each begins and its rounds to go (0 for ever, -1 unused). Controller 116 (0x4a4619) opens one with its value as the count; controller 117 with a value of 64 or more (0x4a464d) jumps back to the last one opened, or closes it when its count runs out. The jump lands on the 116 again, so every round opens the loop once more, until all four are in use |
| 0x44d472 | Events of the music window: items 0x30d4 to 0x3105 play song item - 0x30d3, 0x3106 switches the music off. The window (0x44d399) has 14 buttons |
| 0x41419c | Audio CD only: when the track ended, the next by the mode at 0x5f7cb9 (0 the same, 1 random between the tracks at 0x5f7cbd and 0x5f7cc1, 2 the next) |

Song 1 starts with the main menu and repeats until the player picks
another in the music window. Nothing changes the MIDI song by itself.
The songs last one to four minutes. Each opens a loop with count 0 after
its intro (controller 116) and jumps back just before its end (117), so
it never reaches the end. Songs 7 and 14 open the loop but have no 117:
they play to the end, and the loop count 0 of the sequence starts them
again.

### Volume

The MIDI volume ("Midi Lautstärke") in the in-game options window is AIL's sequence volume:
every channel's volume (controller 7) goes out again as the song's value
times the volume / 127, for all channels at once. One click of the arrow
is 8 steps (127, 119, 111, ...). Each of the 14 songs (SNG_0001 to
SNG_0014) has a channel at 127, so the loudest channel of such a burst is
the volume itself; songs that fade a channel of their own send one
controller at a time. runtime/music.c reads the volume this way for the DS
music.

## The English build

`S2.EXE` English (UK) 1.51, sha256 `38ad44d1...`, is built from the same
sources as the German one and has the same size. `tools/addrmap.py`
pairs the two:

- Code up to 0x45fac6 is at the same addresses. From there to 0x4623c2
  (the menu page builder and its helpers) the code is the same but laid
  out differently: blocks in another order, other stack offsets. Behind
  0x4623c2 everything is 0x30 bytes lower.
- Data moves by 0x18, 0x1a or 0x1c bytes depending on the area, because
  some strings and variables differ in length or place.
- The language word: both builds read the command line options `DT`
  ("Benutze deutsche Sprache.") and `ENG` ("Using english language.",
  strings at 0x570004 and 0x570022) and support both languages, if the
  game's texts are there: `DATA/TXT/*.GER` or `*.ENG`. The English (UK)
  installation has both sets, the German one only `.GER` (with `ENG` it
  stops at start: `ONGAME.ENG` is missing), GOG's only `.ENG`. The
  German build starts the word at 1 and keeps it in initialised data at
  0x5f7924; the English one starts it at 0 and keeps it with the zeroed
  variables at 0x601210. A few instructions read the word after it with
  `mov eax, [0x5f7924]; sar eax, 16`, which is why addrmap.py could not
  map 0x5f7924 on its own.
- The English main menu shows text 0x154 ("The Settlers II Gold
  Edition") in a widget at (0, 16, 320, 100) where the German one has its
  logo, and has no date line (text 0x164). The copyright line is in the
  same place.
- Menu texts come from the game's own text files, so the game's buttons
  are English ("Back", "Unlimited play"); text IDs and item numbers are
  the same.

## The GOG build

GOG sells the English (US) 1.51 with `S2.EXE` sha256 `2ca89f36...`, 4608
bytes smaller than the others. It calls itself "The Settlers II Mission
CD. V1.51. Copyright BlueByte 1996": an earlier build of 1.51 than the
German and English Gold Edition executables (1997).

- The code differs in small amounts in 58 places between 0x413202 and
  0x4797d7 (German addresses) and ends up 0x4f0 bytes shorter; it has
  4568 functions where the Gold builds have 4571.
- The game window's key handler (0x443ffc) does not yet check the pause
  word 0x601282 before most keys, so keys act during a pause, and lacks
  the case for key code 0x19 with Alt, which calls 0x446d50 in the Gold
  builds. V and the cheat's speed keys are the same.
- The productivity window does not yet clear the bar pointers of the
  rows without a bar, nor does its refresh skip them, which crashed a
  Roman campaign game (see [Bugs of the game](#bugs-of-the-game)).
  Others of the 58 changes may be fixes of the same kind that this
  build lacks; they have not been gone through one by one.
- The language word is at 0x601154 and starts at 0, as in the English
  Gold build.
- The main menu is laid out as in the English Gold build.
- The GOG installer keeps the initial `SAVE` folder (with `MISSION.DAT`,
  which the game needs at start) in `__support/save/SAVE`; GOG's DOSBox
  setup puts it in place. Its `MISSION.DAT` reads `1111000000`: the
  first four chapters open, where the CD versions open two.
- Heroic (gogdl, tried with the Flatpak) installs the game without that
  step: the game's folder has no `SAVE` and no `__support`, and the
  support files stay in Heroic's config folder, under
  `gogdlConfig/heroic_gogdl/gog-support/1207658786/1207658786/` (`app/`
  with the DOSBox configs, `save/SAVE`). The config's `save_defaults`
  gives such a copy its `MISSION.DAT`.

## The Polish GOG build

GOG's Polish edition has the English (UK) 1.51 `S2.EXE` (sha256
`38ad44d1...`) with two bytes changed (sha256 `04cfb8d4...`). It runs with
`config/s2_v151_en.json`, which lists the hash in `sha256_variants`.

- The two bytes are the `jg` at 0x494bb3 (`7f 12`, English 0x494b83),
  now two `nop`s. It follows `cmp edx, 0xbf` in the loop of 0x494b7c, which
  adds up the glyph widths of a string and counts only the codes 0x20 to
  0xbf. Without the `jg` the codes above 0xbf count too, which the Polish
  letters need.
- Its file names are in mixed case (`Gfx/Textures/Tex5.lbm`), and the
  drivers come in two folders, `DRIVERS` with `DIG.INI` and `MDI.INI` and
  `Drivers` with the rest. Where case counts (Linux) both exist side by
  side, and the installer puts them into one.
- The other builds keep the check. Whether the width of a text with a
  code above 0xbf (ß is 0xe1) is wrong in them has not been looked at.

## Rendering

| Address | What |
|---|---|
| 0x486b80 | One pass of a window loop (EAX the window): copies the dirty rectangles to the screen through vtable slot +0x78, then 0x486f40 hands the event queue on; returns `[window+0x9a]`. The game window (from 0x444956) and the menus (0x45eb78) call it about 60 times a second. `patches/s2/present.c` ends a frame at its return. |
| 0x49eb08 | Sets the VESA bank (`int 10h` AX=4F05 through the `int386x` thunk 0x4a87ac). The screen copies switch banks per rectangle, so one frame goes back to bank 0 as often as a changed rectangle reaches the top 64 KB of the screen. |
| 0x630084-0x636084 | Per-scanline table of the landscape renderer, sized for 1024 lines. The config moves it to a new object at 0x700000 with room for 4608 lines (`relocate`, scale 6). Splitting it at referenced addresses broke the renderer, so it moves as one piece. |

## Bugs of the game

Under DOS/4GW every address below the end of memory reads something, so a
wrong index only gave the game a wrong value. ReSettlered II maps only what
the game uses, and the same read faults. The config's `fixes` swap the
bytes before the recompile; a fix that needs more than a byte is a
patch in `patches/s2/`.

| Address | Bug | Fix |
|---|---|---|
| 0x4666c1 | Widget draw 0x4665f9 loads a 16-bit index with `movzx eax, word [eax+0x12]` and checks it with `cmp eax, -1`, which can never match: the "none" value 0xFFFF goes on as 0xFFFF * 0x1b into the table of 27-byte records at `[0x601d08]` (0x5fb00c) and reads 1.7 MB past it, for a text ID (`0xfa + word * 5`). Seen as a fault at guest 0x7aaff2 in the message window after a geologist's report. | `movsx` (0F B7 to 0F BF at 0x4666c2): 0xFFFF becomes -1 and the check skips the table, keeping the default text. In every config: English 0x466692, GOG 0x4661da. |
| 0x4639d9, 0x463d46 | The productivity window (main selection, text 0x93 "Produktivität") builds a row for each of 20 production buildings (types from the table 0x5fae80, values the bytes at player + 0x26d6 + type) and keeps the rows' bars in an array at window + 0x6b. In the Roman campaign a building the chapter does not allow (word player + 2 * type is 0, game type 1) gets the picture `io170` ("?") and no bar. The Gold builds set its entry to 0 (0x463aa0) and the refresh, vtable +0x64 at 0x463d46, skips 0. The GOG build (0x463519, refresh 0x46386c) does neither: the entry keeps the heap's leftovers, and when the sum of the values changes (0x463dba) the refresh stores a byte at that pointer + 0x12 (0x4515e8). A player's GOG game crashed this way (fault at guest 0x5f294412, the entry of row 6); an entry that happens to be 0 writes into the low megabyte unnoticed. | `patches/s2/prodfix.c` wraps the constructor (`FN_PROD_WINDOW`): it clears the array before, and points each entry still 0 afterwards at a spare bar from `mod_alloc` that is on no child list. Nothing else reads the array. Always on, in every build. |

## Sound (Miles AIL 3.03)

AIL reads `DRIVERS\DIG.INI` and `DRIVERS\MDI.INI`, loads the named driver
into DOS memory and calls it with `int 66h` through DPMI 0300h. AX is the
function, BX the driver number. With `--nosound`, or when no audio device
opens, the runtime hides both files (`hidden_file` in `runtime/dos.c`) and
the game runs as without a sound card. A driver loaded without the
runtime's tables behind it fails in AIL ("Could not allocate build
buffer").

Driver header (`AIL3DIG` / `AIL3MDI`): +0x2E service rate, +0x32 driver
number, +0x34 this ISR, +0x36 previous ISR (the `int 66h` chain), +0xBA
name. The code table at 0x10A lists the entry points the analysis seeds.

| Function | Meaning |
|---|---|
| 0x300 DRV_INIT, 0x301 DRV_GET_INFO, 0x302 DRV_SERVE, 0x303 DRV_PARSE_ENV, 0x304 DRV_VERIFY_IO, 0x305 DRV_INIT_DEV, 0x306 DRV_SHUTDOWN_DEV | Common. GET_INFO returns DX:AX = description table, CX:BX = state table. |
| 0x400-0x405 | Digital: hardware volume, start playback (CX rate, DX format: bit 0 16-bit, bit 1 stereo), stop, record |
| 0x500-0x506 | MIDI: volume, instrument manager, MIDI_XMIT (CX messages at state table + 0x100), timbre functions |

Digital state table: +0 and +4 far pointers to the two buffer halves, +8
`active_buffer`, toggled when a half is done, -1 when stopped. AIL's timer
routine refills the finished half.

Things the AIL code needs from the machine: selector 0x40 must point at the
BIOS data area, and BDA 0x463 must hold 0x3D4, because `AIL_delay` polls
the retrace bit through it. The mixer calls through a table at 0x4ad44c
that has null slots.

The FM drivers detect the chip by starting OPL timer 1 and polling the
status port about 200 times. `opl.c` advances its timer clock by a
microsecond per status read so that works on any host speed. ADLIBG.MDI
also probes the AdLib Gold's control chip, which is not modelled.
