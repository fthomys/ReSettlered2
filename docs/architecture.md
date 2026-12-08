# Architecture

ReSettlered II turns the DOS executable of Die Siedler II Gold (`S2.EXE`,
Watcom C++, DOS/4GW) into C and links it with a native runtime. Nothing is
emulated at run time: every guest instruction becomes C code before the
build, and the services the game asked DOS, DOS/4GW, the BIOS and the PC
hardware for are answered by C functions on top of SDL3.

```
S2.EXE ──► build/recomp/recomp ──► gen/*.c, image.bin ─┐
DRIVERS/*.MDI ──────┘                                   ├─► cc ─► build/resettlered
runtime/*.c, patches/s2/*.c, mods/*/*.c ───────────────┘
```

`make GAME=dir` runs the whole chain. `gen/` and `build/` are derived from
the player's game files and never committed.

## The recompiler (recomp/)

`build/recomp/recomp`, built from `recomp/` with Capstone 5.0.9 (x86
only, `third_party/capstone`), translates `S2.EXE` into `gen/`. It began
as a port of a Python recompiler and wrote the same `gen/` byte for byte
for the German, English and GOG 1.51 before the Python version was
removed. A few of its quirks stay on purpose, because every build was
tested with the code they produce; comments in `an.c` mark them.

| File | Job |
|---|---|
| `le.c` | Loads the Linear Executable: objects, page map, fixups. Relocates the image by `delta` (0x400000) so the low megabyte stays free for DOS-style buffers and the VGA window. `le_relocate_range` moves a table to a new object to give it room. |
| `an.c` | Finds the code. Capstone decodes; the `Analyzer` follows control flow from seeds. |
| `codegen.c` | Writes one C function per guest function. |
| `recomp.c`, `main.c` | Command line driver: picks the config by the executable's sha256, runs analysis and code generation, recompiles the FM music drivers, writes `gen/`. |
| `json.c`, `sha256.c`, `util.c` | Reads the configs, hashes the executable; memory, strings, hash maps and files. |

The developer tools in `tools/` are Python 3 with the standard library
unless noted; only `pngtoc.c` and `bin2c.c` are part of the build.

| File | Job |
|---|---|
| `le.py` | The loader of `recomp/le.c` in Python, for `addrmap.py`; the two must relocate alike. |
| `peek.py` | Prints bytes or strings of the relocated image at a guest address, for reading the game's tables. |
| `logo.py` | Draws the logo and the window icons in `assets/` from the font in `third_party/unifrakturcook`. Needs Pillow; not part of the build. |
| `pngtoc.c` | Turns `assets/icon-*.png` into `build/icon.c` for the window icon. C with its own inflate, so the build needs no Python; the runtime cannot decode PNGs with SDL itself, since `SDL_LoadPNG_IO` is new in SDL 3.4 and the program also runs on 3.2. |
| `package.sh` | Packs the launcher program for players on the system it runs on: AppImage and tar.gz, DMG, or a Windows folder and zip, with SDL3, `tcc/`, `maps/`, the licenses and a README. The CI runs it; `make dist` too. |
| `bin2c.c` | Turns the launcher window's fonts into `build/fonts.c`, so the window can show its pages and errors even when nothing next to the program can be read. |
| `addrmap.py` | Finds the addresses of one build of the game in another (German and English 1.51, for example) by pairing their relocation records, and checks each result against the bytes. Not part of the build. |

### Finding code

The entry point is the only certain seed. Every fixup target is a
candidate, because function pointers, vtables and jump tables all need
relocations in an LE file. That makes discovery close to complete: 88% of
the code bytes are reached, the rest is dead code or data.

A candidate is followed speculatively (`Analyzer.explore`) and dropped as
a whole if any path from it:

- fails to decode, or runs into data or a known table;
- has an instruction that straddles a fixup (real instructions contain
  fixups only in their immediate or displacement fields);
- uses an absolute address above the low megabyte without a fixup
  (`bad_abs`);
- overlaps instructions already known;
- jumps outside the code objects.

A candidate that only appears as an immediate in code also has to pass the
junk heuristics (`JUNK`, `PLAUSIBLE_INTS`), since such immediates are often
plain numbers. One referenced from data skips them: real code there uses
rare instructions (`pushal`, `retf`, `sidt`) on purpose. Three or more
consecutive dword fixups form a table and are never decoded as code.

`find_table` resolves `jmp [reg*4+table]`, `jmp [reg+table]` and call
tables, including call tables with null slots (the AIL mixer has one).

`analysis.log` in `gen/` lists every decision that was not obvious.

### Generated code

- A guest function at address X becomes `void f_X_orig(void)` with
  `f_X` (8 hex digits) as a weak alias, declared at the top of its
  `gen/code_NNN.c` with `GAME_FN` from `gen/funcs.h`. Mach-O has no
  aliases, so on macOS `f_X` is a hidden weak function whose only
  instruction jumps to `f_X_orig`. TinyCC takes an alias only after the
  function it names, so there `GAME_ALIAS` after each function defines
  it. Every call goes through `f_X`, so a mod
  or patch that defines `f_X` replaces the function everywhere.
- Each instruction is kept above its C code as a comment, so `gen/` reads
  as an annotated disassembly.
- Basic blocks become labels inside the function, jumps become `goto`.
  A jump into another function is a tail call (`f_Y(); return;`). Code
  shared by two functions (a common epilogue below the entry) is reached
  with `goto L_entry` at the top.
- Registers and flags live in the global `cpu` struct (`runtime/cpu.h`).
  Flags are only computed where a later instruction reads them. Across
  calls, the flags a caller reads after a return become live at the
  callee's returns, and the flags a function reads on entry before it
  sets them, its own or ones it passes through to a return, become live
  before each direct call of it and at each jump or fall-through into
  it. Targets of indirect calls and jumps are taken to read none on
  entry: assuming all of them would make every flag live everywhere.
  Watcom's `int386x` helper reaches its `int N; ret` stub through
  `push`/`ret`, which the analysis does not follow, so its CF counts as
  passed through from the callers, which then compute it once more.
- Guest memory is `MEM + address`, through `RB/RW/RD/WB/WW/WD`.
- x87 instructions are decoded from the raw opcode bytes, because
  disassemblers disagree on operand order for the reversed forms
  (`fsubr`, `fdivr`). The FPU stack holds `fpreg` (`cpu.h`): `long double`
  on x86-64 Linux and macOS, `double` elsewhere, where `FLD80`/`FST80`
  convert 80-bit operands and `F_(sin)` picks `sin` instead of `sinl`.
- Only functions that load DS or SS add segment bases to implicit memory
  accesses (`seg_dynamic`). Watcom's startup code reads the PSP and
  environment through selectors; everything else runs flat.
- `runtime_imm` in the config replaces an instruction's immediate with a
  runtime variable, which is how mode 0x107 gets its size.
- `IRQ_CHECK()` at loop back-edges delivers pending hardware interrupts.
- `functable.c` maps guest addresses to functions for indirect calls and
  jumps (`rt_call`, `rt_jump`).
- `image.c` defines `game_module` (`runtime/module.h`): the image
  objects, entry point, hash of `S2.EXE`, the `user_data` settings and
  pointers to the function and driver tables. The runtime reads `gen/`
  only through it, so the same runtime can take it from a module that
  TinyCC compiles at start ([launcher.md](launcher.md)).

### Call protocol

`CALL` pushes the guest return address on the guest stack, as the CPU
would, and on a shadow stack. `RET` pops the guest stack into
`cpu.last_ret`. After every call the caller compares `cpu.last_ret` with
what it pushed. Most of the time they match. When they do not,
`rt_ret_mismatch` decides:

- The popped address is a function or a code address the shadow stack
  does not hold: a `push x / ret` jump (Watcom's `int386` stubs do this).
  The code there runs as a continuation.
- It is a magic address (0xFFFF0000 and up): an interrupt handler chained
  to the default handler with `retf`. The runtime runs the default.
- It is further up the shadow stack: C++ exception unwinding or `longjmp`.
  Callers return until the frame that owns the address is reached.
- Anything else is fatal, with a guest backtrace taken from the shadow
  stack.

The shadow stack is also why a fatal error prints an exact guest call
stack.

### Real-mode code

The Miles FM music drivers (`DRIVERS/SBPRO2.MDI` and others) are 16-bit
real-mode programs. `recompile_driver` runs the same analysis with
`mode16`: operand and address size flip, every access adds its segment base,
the stack is SS:SP, and indirect transfers go through a per-driver
`d_<name>_dispatch(offset)`. The output is `gen/drv_<name>.c` with the
original file embedded, registered in `gen/drivers.c`. Helpers are in
`runtime/rm.h`. A driver file that is missing, unreadable or no AIL 3
driver is left out with a warning; the runtime plays General MIDI for a
loaded driver it has no translation of (`fm_driver` in `runtime/sound.c`),
so the game starts without it.

## The runtime (runtime/)

| File | Replaces or provides |
|---|---|
| `main.c` | Options, guest memory, loading the image, the guest thread, `fatal` |
| `dispatch.c` | Indirect calls, return mismatches, software interrupts, port routing, real-mode calls (`rt_int_rm`, `rm_driver_call`), native callback slots (`rt_register_cb`) |
| `dos.c` | DOS `int 21h` and `int 2Fh`; DOS paths map case-insensitively into the game directory; `dos_mount` shows directories that come with ReSettlered II in its root (`maps/` as `RSMAPS`, the data folder's `dsmaps/` as `DSMAPS`); `dos_count` tells the patches how many files the game would list in one |
| `dpmi.c` | DOS/4GW and DPMI `int 31h`: descriptors, DOS memory, extended memory, interrupt vectors, real-mode interrupt calls (0300h) |
| `video.c` | VGA and VESA BIOS `int 10h`, banked window and linear framebuffer, palette ports, retrace |
| `framestats.c` | Frame times: game frames (work, colour conversion) from `video.c`, presents (new or repeated, upload, gaps) from the presenting side; once a second a summary, drawn in the window with SDL's debug font when `show_fps` or `--fps` is on, and logged at debug level |
| `input.c` | Keyboard controller and the mouse driver `int 33h`; which keys and buttons are held, for patches. The window thread queues events for the guest thread; motion with unchanged buttons is merged into the motion still waiting, so a busy guest cannot lose a key or button release behind a full queue |
| `irq.c` | Timer chip (PIT), interrupt controller (PIC), IRQ delivery |
| `sound.c` | Miles AIL `int 66h` drivers: digital audio natively, music natively (General MIDI) or through a recompiled FM driver |
| `music.c` | General MIDI synthesis with TinySoundFont |
| `dsmusic.c` | the two recorded pieces of Die Siedler DS (`--music ds`): the menu piece in menus, the game piece in a game, faded out when the game's MIDI stops |
| `opl.c` | The OPL2/OPL3 FM chip, with Nuked OPL3 |
| `wav.c` | `--wav` recording |
| `discord.c` | Discord's Rich Presence over the Discord client's local socket (a named pipe on Windows), on a thread of its own; the patches say what to show (`discord_show`) |
| `icon.h` | The window icon in several sizes, from `build/icon.c`; `platform_sdl.c` sets it |
| `userdata.c` | The player's data folder (SDL's pref path or `--user-dir`): mounts what the game writes there (config `user_data`) and fills a new or empty save directory from the game's; writes the files the game cannot start without when they are still missing (config `save_defaults`) |
| `settings.c` | The runtime's own preferences, `settings.ini` in the player's data folder; the ReSettlered II pages, the launcher and the patches read and write them, from any thread. The game runs as its own process on the desktop, so the launcher reads the file again when the game ends; `settings_set` writes the whole file from memory and would otherwise put back the values from before the game |
| `patchlist.h` | The patches a player can switch: key in `settings.ini`, group (comfort or game), parent, default, values, whether a phone offers it; shared by the game's Patches page and the launcher, header only so TinyCC needs no export |
| `version.c` | Git revision, OS and CPU for the main menu line; the Makefile writes `build/version.h` |
| `mod.c`, `mod.h` | Mod and patch interface |
| `platform_sdl.c` | Window, presenting frames (pixel art or smooth scaling), fullscreen, screenshots, input capture, headless mode, input scripts |
| `png.c` | Screenshots |
| `dsmaps.c` | `--ds-maps`: the maps of a Die Siedler DS cartridge image into `dsmaps/` in the data folder, with 8.3 names, repaired headers and no map twice, and its music into `dsmusic/`. A file whose title is not THE SETTLERS is turned away before its tables are read, lengths past the end of the file are refused, and each directory of the name table is entered once, so a damaged image cannot make the walk run for ever |
| `host.h`, `host_posix.c`, `host_win32.c` | Operating system services: address space, threads, faults, time; POSIX for Linux and macOS, Win32 for Windows |
| `cpu.h`, `fpu.h` | CPU state and helpers used by the generated code |
| `rt.h`, `image.h` | Shared declarations, memory map |
| `module.h`, `module_static.c` | The game module (`game`): what the runtime takes from `gen/`; the build with make links it in |
| `launcher.c`, `launcher.h` | The launcher window of `resettlered-tcc`: first start (game folder, the original-or-ReSettlered II tick, copy, DS image, translation), the main page and the Maps, Settings and Tools pages, error windows, the game as a process of its own that it hides for, its fatal error or the game's own message afterwards, a new start on exit code 2 and 3; copying, maps and translating on a thread of their own; test scripts |
| `ui.c`, `ui.h`, `truetype.c` | The shared drawing kit (used by the launcher window, phone HUD and live in-game overlay) in the look of the game's menus: its pictures behind the pages, buttons with mottled faces and stone edges made from noise in the game's colours, framed windows, checkboxes, scrollable lists, modal dialogs over a dimmed page; text in Alegreya Sans, UnifrakturCook and Cinzel for Roman numerals (built in by `tools/bin2c.c`, rendered by stb_truetype at the screen's pixel size); keyboard focus |
| `overlay.c` | Live in-game ReSettlered II options overlay (Settings, Patches and Keys tabs, localized in English and German) drawn over the running game via `ui.c` using the game's `patter01` window texture (captured in `frame.c` via `FN_PICTURE`, with a procedural fallback), triggered from the button injected into Settlers II's in-game Options window or via Alt+O |
| `lbm.c` | Reads the game's menu pictures (IFF "PBM ", ByteRun1) from the player's copy for the launcher window |
| `launcher_de.c`, `launcher_en.c` | The launcher window's texts, one UTF-8 table per language, picked by the system's language with English as the fallback |
| `update.c`, `update.h` | The launcher's updates: reads the channel's release through the GitHub API, compares the commit line in its notes with this build, downloads the asset for the system, checks it against the sha256 GitHub lists for it and installs it (silent installer, AppImage or app swapped) |
| `net.c`, `net.h` | Downloads with the system's curl (Android: Java's HTTPS), HTTPS only, and the background processes the launcher and its updates start |
| `soundfont.c` | The SoundFont for General MIDI in `soundfonts/` of the data folder: one the player chose, checked to be a SoundFont 2, or GeneralUser GS downloaded and checked against its sha256; a new one replaces the old only once it is complete |
| `install.c` | The game's copy in `game/` of the data folder: checks the `S2.EXE`'s sha256 against the configs and copies what the game opens, for the launcher window and `--install DIR`, reporting its progress |
| `module_tcc.c`, `tcclibc/` | `resettlered-tcc`: translates `S2.EXE` into the data folder by starting itself as `--translate` (the recompiler is linked in), builds `gen/` and the patches with the gcc beside the program into `gen/gcc/game.dll` or `game.so` and loads that (Windows and Linux, [launcher.md](launcher.md#the-gcc-module)), else compiles them with libtcc at start; hands the runtime and C library functions to either (`exports`), runs the constructors; `tcclibc/` are the only C headers the game code sees there |

### Processes

`resettlered-tcc` started without a game to play opens the launcher
window. That process never runs game code: for Play it starts itself
again with `-g`, `--gen` and `--launched`, hides its window and reads what
the game prints until it ends. To translate `S2.EXE` it starts itself with
`--translate`, since the recompiler keeps its memory to the end. All of
them write to the same `resettlered.log`, in append mode; a game started
with `--launched` leaves fatal errors to the window instead of opening a
message box.

### Threads

| Thread | Runs |
|---|---|
| main | SDL events, presenting frames, the input script (`platform_run`) |
| guest | All game code, with a 256 MB stack because guest calls nest on it. Hardware interrupts are delivered here, at `IRQ_CHECK` points. |
| timer | Sets `rt_irq_pending` at the PIT rate the game programmed |
| frame | Wakes the guest every 4 ms so input and presentation keep up while the game waits |
| SDL audio | Stream callbacks: digital audio (`sound.c`), General MIDI (`music.c`), FM (`opl.c`) |

Game code never runs on two threads at once. Interrupt handlers run on
the guest thread between two blocks of game code, with the registers
saved and restored as the CPU would.

### Guest memory

One reservation of 4 GiB + 64 KiB at the fixed host address
`MEMBASE` (0x100000000000), so a guest pointer is an offset into it.
Pages are committed on demand.

| Guest address | Use |
|---|---|
| 0x00000-0x003FF | Real-mode interrupt vectors |
| 0x00400 | BIOS data area (selector 0x40 points here) |
| 0x10000 | PSP, then the environment |
| 0x20000-0x9FFFF | DOS memory (DPMI 0100h) |
| 0xA0000 | VGA window (banked modes copy it to and from VRAM) |
| 0xC0000 | VBE strings and mode list |
| 0xC8000 | Sound driver tables (`sound.c`) |
| 0xC9000 | Stack for real-mode driver calls |
| 0x400000 | The game image |
| 0x01000000-0x3FFFFFFF | Extended memory (DPMI 0501h), the game heap lives here |
| 0x40000000-0x4FFFFFFF | `mod_alloc` |
| 0xE0000000 | Linear framebuffer, 32 MiB |
| 0xFFFF0000 and up | Magic addresses: calling one runs a native routine |

### Interrupts and DOS services

`int n` in the game calls `rt_int`. A vector the game hooked runs the
game's handler; otherwise `hle_service` answers (`int 10h`, `16h`, `21h`,
`2Fh`, `31h`, `33h`, `66h`, `1Ah`). Calls that the game sends to real mode
through DPMI 0300h end up in the same functions with `Regs.rm` set, so
segment values are paragraphs instead of selectors.

A handler the game installs can chain to the previous one, which is the
runtime's: a magic address whose `iret` the runtime plays back. For a
service (everything but the hardware interrupts and 1Bh, 1Ch, 23h, 24h)
CF and ZF come from the service, as DOS puts them into the flags on the
stack; the rest come from the frame. The game hooks only 08h, 09h and
24h today.

DOS memory (DPMI 0100h to 0102h, DOS 48h and 49h) is one list of blocks,
each with one selector that follows the block's size; a block grows only
up to the next one. DPMI 0000h hands out its CX descriptors in a row.
The game calls 0000h with CX=1 only, 0100h and 0101h, but not 0102h
and not DOS 48h, 49h or 4Ah (traced during a free game with seafaring).

### Video and frame pacing

Banked VESA modes copy the 64 KB window to and from a VRAM buffer on every
bank switch. A patch marks the end of a frame with `video_frame_end()`
(`patches/s2/present.c`): the runtime presents it, then waits until the
main thread has taken the picture (woken by a condition variable the
moment it is) and a shortest interval has passed, servicing interrupts
meanwhile. So the game draws in step with the display, at its refresh
rate (measured: 238 to 239 frames on a 240 Hz monitor, one or two shown
twice a second), instead of at 60 beside it. That is the comfort patch
`display_pace` (off: the old steady 60); its value `max_fps` (0, the
default, follows the display; 60, 120, 144, 240) sets the interval;
headless runs keep 60. The game's speed does not depend on it. A frame
that takes longer than 80% of the display's period moves the pace to every
second (third, fourth) period, back only below 60% of the faster one: one
period now and two the next juddered while dragging at 2560x1440 on 240
Hz, a steady 120 does not.

A patch can also provide a separate high-resolution map buffer
(`video_frame_map`; `zoom.c` does in single-player mode when `map_scale` is
set independently of the UI, while split screen renders in place). During
`FN_RENDER_MAP`, the main map view temporarily renders into larger reusable
`mod_alloc` bitmaps (sized to the display or grown geometrically up to
`VIDEO_MAX_W x VIDEO_MAX_H`) and restores its original pointers afterwards so
cleanup frees only game-owned memory. The UI's map bitmap holds a sentinel
palette index (`0xFC`) under the top-right status icons and UI windows;
`video.c` compares the 8-bit map buffer and palette generation against the
last uploaded frame so static frames skip palette conversion and GPU uploads,
converts changed frames directly into `platform_sdl.c`'s staging buffer
(`platform_map_begin`) and swaps buffers under `frame_lock` without copying,
while updating the transparency mask (keeping non-main map views such as
observation windows opaque) and crop rectangle every frame. `platform_sdl.c`
draws the high-resolution map texture behind the alpha-keyed UI texture with
GPU zoom and smooth scroll, and `FN_MAP_EVENT` maps UI pointer coordinates
back into high-resolution map coordinates. Live window and display metrics
(`platform_output_size` from `SDL_GetRenderOutputSize`,
`platform_display_size`, `platform_display_scale_pct`) let `resolution.c`
refresh mode 0x107 via `video_set_custom_mode_cb` right before VBE mode query
(`4F01`). Mid-match, `present.c` checks `resolution_live_resize()` after
`FN_WINDOW_RUN` on the game window: once a resize settles (150 ms), it saves
the camera center (`zoom_save_camera`), locates the game's display manager
(checking the global slot before `RES_CHOICE` first, then the active call
stack, validating all fields via `dpmi_in_heap` and the live `SCREEN` and
game window pointers, requiring no new guest addresses), and triggers the
game's own screen and window rebuild loop so the border, toolbar and map fill
the new window aspect ratio with no letterboxing. When dynamic resolution is
off and `map_scale` is independent, `zoom.c` still resizes the
high-resolution map buffer live.

A patch can also say that a rectangle of the frame shows the map a
fraction of a game pixel further on than the game drew it
(`video_frame_shift`; `zoom.c` does, with the camera's position beyond
whole map pixels from `camera.c`). The presenting side draws the picture,
then that rectangle again from a source moved by the fraction, so on a
scaled display the map moves in screen pixels instead of game pixels.
Zoomed in, `zoom.c` takes whole buffer pixels of the fraction into its
enlargement and passes on only the rest. What lies over the map stays in
place: `video.c` compares the screen with the map's own picture and hands
on a mask, and the presenting side draws only the map's pixels shifted,
from a second texture with the rest transparent, over the unshifted
picture. The toolbar, the frame's corners, windows and the pointer differ
from the map's picture and keep still. In a frame where the map was drawn
anew but not yet copied to the screen (more than a quarter differs, every
frame while scrolling) the screen is compared with the last frame's map
and gets that frame's shift. All this only where a game pixel covers more
than one and a half of the display's; at one to one the shift would not be
seen and costs a few milliseconds a frame. Pictures handed over between
the game's frames (`video_frame_tick`: menus, loading, a new video mode)
carry no shift, and the presenting side drops a rectangle that does not
fit the picture. Before that, ending a 1280x720 game left the last shift
standing; the slower TinyCC build handed over the new 640x480 menu from
the tick while the menu was being set up, and the layer was read from
past the end of the smaller picture (a host fault while the guest was in
0x462188).

Without `video_frame_end` marks for a quarter second, a switch back to
bank 0 is taken as the end of a frame instead. That guess breaks for games that copy only changed rectangles: at
2560 pixels a bank holds 25 rows, and with the pointer near the top edge
one frame returned to bank 0 several times, each time showing half a frame
and waiting up to 16 ms. Mode 0x107 has the size in `video_custom_w/h`; see
[game-notes.md](game-notes.md#screen-modes-and-the-resolution-menu).

### Input

The game moves its pointer by mickeys from the mouse driver. Without a
button held, the runtime writes the host position into the game's pointer
(`mouse_xy` in the config) so pointer and host cursor match exactly. With a
button held it sends host deltas instead, since the game pins the pointer
while dragging. Every right-drag captures the pointer in SDL relative
mode, also when it grabs the map: the game's drawn pointer stays put, and
a free host pointer would run into the screen edge unseen and stop the
grab. While captured, `input_host_pointer` moves on by the relative
motion. Keys arrive as PC
scancodes through IRQ 1 and port 0x60.

### Sound

AIL loads a driver file into DOS memory, points `int 66h` at it and calls
it through DPMI 0300h. `sound.c` finds the driver by number and answers:

- Digital audio (`.DIG`): the runtime implements the driver. AIL mixes
  into two halves of a buffer and the SDL callback plays them alternately,
  toggling the half the driver reports as active.
- Music (`.MDI`): if the loaded file is one of the recompiled FM drivers,
  the call runs that driver (`rm_driver_call`), which writes OPL registers
  to `opl.c`. Otherwise the runtime implements a General MIDI driver and
  sends the MIDI messages to TinySoundFont.

## Mods and patches

`runtime/mod.h` is the interface: `MOD`, `MOD_REPLACE`, `MOD_ORIGINAL`,
`MOD_RETURN`, `MOD_CALL`, `mod_alloc`, `mod_log`. A replacement defines
the strong `f_X`, which wins over the weak alias at link time. `mod.c`
checks at startup that every replacement names a real function start and
is linked in.

- `mods/<name>/` holds the player's mods; [mods/README.md](../mods/README.md)
  is the guide.
- `patches/s2/` holds fixes and features that come with the recompiler,
  selected by the config's `patches` key. They name game addresses only
  through the table the config's `patch_addresses` points to
  (`patches/s2/v151_de/addr.h`, `v151_en/addr.h`, `v151_gog/addr.h`),
  which the Makefile puts
  on the include path. `MOD_REPLACE(FN_MAP_DRAW)` works because the mod.h
  macros expand their argument before pasting it into `f_<address>`.

The binary carries one `S2.EXE`. The recompiler stores an FNV-1a hash of the
file in `gen/image.c` (`game->exe_fnv`), and `check_game_exe` in `runtime/main.c` refuses a
game directory whose `S2.EXE` differs, since another build has its code
and data elsewhere.

The patches:

| File | What |
|---|---|
| `menu.c`, `menu.h` | Owns the menu functions (page builder, events, texts, backgrounds) and lets the other files hook in, since a function can be replaced only once |
| `options.c` | The ReSettlered II pages on the main menu (Patches, Einstellungen and key overview) plus the `FN_WINDOW_ADD` hook that expands Settlers II's in-game Options window and adds a green "ReSettlered II" button above End Game whose cloned vtable click slot (`rt_register_cb`) opens the live overlay (`runtime/overlay.c`), syncing setting changes back to the guest thread each frame |
| `lang.h`, `lang.c`, `lang_en.c`, `lang_de.c` | The texts of the patches, one UTF-8 table per language, picked by the game's language word with English as the fallback; `menu_set_string` turns them into the fonts' code page 437 |
| `name.c` | The ReSettlered II line on the main menu |
| `resolution.c` | Modern sizes in the resolution menu |
| `frame.c` | The map frame at any size |
| `present.c` | Tells the runtime where a frame ends (the return of the window loop 0x486b80), so banked modes present whole frames |
| `zoom.c` | Wheel zoom of the map view |
| `geologist.c` | "Geologe" for "Gelehrter" in the German texts of the jobs and the game's buttons (comfort patch "Geologe statt Gelehrter"), through the text filter of `menu.c` (`MenuHook.filter`, after `FN_TEXT`) |
| `pointer.c` | Comfort patch "Aktionsfenster: Zeiger bleibt stehen": `FN_POINTER_TO`, through which the activity window moves the game's pointer onto its first button and back, does nothing while the patch is on |
| `motion.c` | Figures between simulation steps: draws each walking figure with its "still to go" byte set between its value a step ago and now, then restores it (comfort patch "Figuren laufen flüssig", off by default) |
| `shipfix.c` | Fixes of the ship transport, sub-patches of "Seefahrt-Fehler beheben": the load share rounded up and reckoned in full (`FN_WARE_SHARE` replaced), requests deleted while counted at a harbour taken off there (`FN_REQUEST_DELETE`), ships bound for a destroyed harbour's anchorage reset (`FN_SHIPS_HARBOUR_GONE`) |
| `prodfix.c` | Always on: the productivity window of the GOG build leaves the bar pointers of rows without a bar unset and its refresh writes through them; empty rows get a spare bar nobody draws (`FN_PROD_WINDOW` wrapped). The Gold builds clear and skip those rows themselves, see docs/game-notes.md, "Bugs of the game" |
| `unlock.c` | The cheat "Römische Kampagne: alle Kapitel frei": keeps the menu window's copy of `SAVEMISSION.DAT` (read by `FN_MENU_INIT`) and sets all ten chapters open before each page is built (called from `menu.c`), or puts the real flags back; and "Welt-Kampagne: alle Länder frei": `FN_WORLD_OPEN` answers yes for every land |
| `camera.c`, `keys.c` | Keyboard scrolling, and grabbing the map with the middle button and, with `drag_board` on, the right one (`zoom.c` then stops the game's own right-drag); `keys.c` owns the game window's key handler |
| `speed.c` | Game speed |
| `seafaring.c` | Harbours and ships in free games: ship pictures always, the shipyard's button on maps with harbour sites, generated harbour sites when switched on |
| `cdfiles.c` | A picture of the game's own for the credits picture the German and English (UK) versions leave on the CD |
| `maps.c` | The map chooser's "ReSettlered" section (the short name: its buttons are narrow), listing `maps/`, and "Siedler DS", listing the maps `--ds-maps` (`runtime/dsmaps.c`) put into the data folder |
| `heap.c` | Large requests to the game's heap (a quarter megabyte and up) with their caller in the log at the debug level, for "HEAP: Out of memory" |
| `discord.c` | What the Discord status says: main menu, or kind of game, map title and start time; switched under ReSettlered II, Einstellungen |
| `features.h` | What these files call in each other |

## Configuration (config/*.json)

One file per supported executable, matched by sha256.

| Key | Meaning |
|---|---|
| `sha256` | The executable this file describes |
| `delta` | Relocation of the image |
| `extra_entries`, `extra_entry_ranges` | Code the analysis cannot find on its own |
| `noreturn` | Functions that never return |
| `mouse_xy` | Address of the game's pointer position |
| `runtime_imm` | Instruction address → runtime variable for its immediate |
| `relocate` | Tables moved to a larger object |
| `setjmp` | The game's `setjmp`. Each call to it is a place the game's `longjmp` lands on (its error handling): the function that makes the call checks after each of its own calls whether the return is one of those places (`CALLR`, `CALLIR`), and `rt_ret_mismatch` unwinds to them like to an active call (`resume` in `game_module`) |
| `fixes` | Bytes of the game swapped before the analysis (`addr`, `old`, `new`, `why`), for bugs DOS forgave; the recompiler stops if the image does not hold `old` there |
| `patches` | Directory of C fixes for this executable |
| `music_drivers` | Miles FM drivers to recompile from `DRIVERS/` |
| `notes` | Why each entry exists |
