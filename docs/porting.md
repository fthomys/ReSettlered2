# Porting

Linux and Windows 11 on x86-64 and macOS on Apple Silicon (native ARM64)
are tested. This page lists what ties the code to a platform and what the
Windows and macOS ports changed.

## Requirements of the design

These hold for every port:

- **64-bit little-endian host.** Guest memory is one 4 GiB + 64 KiB
  reservation at the fixed host address `MEMBASE` (0x100000000000), so a
  guest pointer is an offset into it (`runtime/cpu.h`). The address must be
  free in the new process; 0x100000000000 is in the user address space of
  64-bit Windows (8.1 and later) and of macOS on Intel and Apple Silicon.
- **x87 registers in `fpreg`.** The x87 model in `runtime/fpu.h` keeps
  the FPU stack in `fpreg` (`runtime/cpu.h`): `long double` on x86-64
  Linux and macOS, which is the guest's own 80-bit format, so
  `FLD80`/`FST80` copy 10 bytes. Everywhere else, Windows included, it is
  `double`; `FLD80`/`FST80` convert, and results lose the extra precision.
  The choice depends only on the target because the runtime (GCC or
  Clang) and the game code TinyCC compiles at start must agree on the
  layout of `cpu`, and MinGW's `long double` has 80 bits where TinyCC's on
  Windows has 64. The game itself barely uses the
  FPU; the 80-bit operands are spills in Watcom's maths library, which a
  `double` survives unchanged.
- **GNU C.** The generated code and the runtime use `__attribute__`,
  `__builtin_expect`, weak symbols and `-fwrapv`/`-fno-strict-aliasing`
  semantics. Use GCC or Clang, not MSVC.

## Platform-specific code

| Place | What differs |
|---|---|
| `runtime/host_posix.c`, `runtime/host_win32.c` | The six functions of `runtime/host.h`. POSIX: `mmap`, `mprotect`, pthreads, `sigaction`, `clock_gettime`. Windows: `VirtualAlloc` (reserve, then commit), `CreateThread` with the stack size as a reservation, a vectored exception handler for faults in guest memory plus an unhandled-exception filter for the rest, `QueryPerformanceCounter`, a high-resolution waitable timer for sleeping. The Makefile builds one of the two. |
| `gen/funcs.h` (written by `recomp/recomp.c`) | `GAME_FN` makes `f_X` a weak alias of `f_X_orig` on ELF and COFF. Mach-O has no aliases, so on macOS `f_X` is a weak function that jumps to `f_X_orig` (one branch instruction; `noinline` keeps the body from being copied into it). It is hidden: dyld would bind an exported weak symbol at load time, and code that takes its address would read it from the GOT. |
| `runtime/host_posix.c` `host_commit` | Rounds to the host page size: Apple Silicon has 16 KiB pages, and `mprotect` refuses addresses that are only 4 KiB aligned. Guard pages between DPMI blocks are 4 KiB, so on macOS a neighbouring block may make one accessible. |
| `runtime/platform_sdl.c` | On macOS the window asks for `SDL_WINDOW_HIGH_PIXEL_DENSITY`, and the desktop size (for the screen scales in the resolution menu) is the display mode times its pixel density. Without the flag a Retina window draws in points and macOS blurs it up. A Mac set to a scaled resolution renders into a buffer larger than the panel (3420x2214 for 1710x1107 points on a 2880x1864 screen), which is why `resolution.c` keeps the screen scales for desktops above 3840x2160. |
| `gen/imagedata.S` (written by `recomp/recomp.c`) | Picks the section and symbol name for ELF, COFF and Mach-O with the preprocessor, so `gen/` does not depend on the system that ran the recompiler. |
| `gen/files.mk` | Written with `/` and LF on every host; make cannot match `gen\code_000.c` against `$(GEN)/%.c`. `GEN_FILES` lists the same sources by name for the TinyCC build, which translates into the data folder; its path may hold a space (a Windows user such as `Max Müller`), and the full paths in `GEN_SRCS` cannot be split there. |
| `runtime/dos.c` | MinGW-w64 has `open`/`opendir`/`strcasecmp`; `mkdir` takes no mode there (a macro drops it), and `localtime_r` needs `-D_POSIX_THREAD_SAFE_FUNCTIONS` (set by the Makefile). |
| `packaging/windows/resettlered.manifest` | Linked into both programs through `resettlered.rc`. It keeps what MinGW's default manifest says (asInvoker, the supported Windows versions) and sets `activeCodePage` to UTF-8 (Windows 10 1903 and later). SDL hands out UTF-8 paths, while `fopen`, `open`, `opendir`, `mkdir` and `argv` use the ANSI code page; with a Windows user name such as `Jürgen` the data folder came out as `Jrgen` and the game stopped at `data\remap.dat`. |
| `runtime/discord.c` | A small connection layer: a Unix domain socket `discord-ipc-N` in `$XDG_RUNTIME_DIR`, `$TMPDIR` or `/tmp`, or on Windows the named pipe `\\.\pipe\discord-ipc-N` (`CreateFile`, `ReadFile`, `WriteFile`, `PeekNamedPipe` in place of `poll`). Pipe names cannot contain `\`, so on Windows `S2R_DISCORD_DIR` is a prefix for the pipe name, not a folder. |
| `runtime/music.c` | SoundFonts are looked for in `soundfonts/` of the data folder (where the launcher's Settings put one), in the game directory, in `soundfonts/` next to the program (all systems; `make soundfont` puts it there on Windows), then in the XDG locations. Listing and loading go through SDL (`SDL_GlobDirectory`, `SDL_LoadFile` and `tsf_load_memory`), which take UTF-8 paths on Windows: `readdir` and `fopen` there use the ANSI code page and failed on names with umlauts, a user folder's too. |
| `Makefile` | Windows is recognised by the compiler's target (`$(CC) -dumpmachine` contains `mingw`), not by `$(OS)`, which an MSYS2 login shell may not pass on. There it builds `host_win32.c`, links without `-lpthread`, names the program `resettlered.exe`, copies `SDL3.dll` into `build/` and makes the venv with `--system-site-packages`. |

The input queue uses an `SDL_Mutex` and the rest goes through SDL3
(windows, rendering, input, audio, the data and Pictures folders), which
covers all three platforms. `platform_sdl.c` runs the event loop on the
main thread, which macOS requires.

## Windows with MSYS2

1. Install MSYS2 (`winget install MSYS2.MSYS2`) and open the UCRT64 shell.
2. `pacman -S make diffutils git mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-python` (Python only for the developer tools and the Discord test)
3. `make -j GAME=/c/Games/Siedler2` and run the checks from
   [development.md](development.md#before-committing).

`diffutils` brings `cmp`, which the Makefile uses to rewrite stamp files
only when they change; without `git` the main menu shows the revision
`dev`. The build compiles Capstone from `third_party/capstone`, so it
needs no Capstone package.

MSYS2's `pkg-config --libs sdl3` adds `-mwindows`, so the program is a
GUI program: no console window opens. Started from an MSYS2 shell it
still logs there, because the shell hands it a pipe. Started from
Explorer or a shortcut it has no console, so the log also goes to
`resettlered.log` in the data folder, and a fatal error opens a message
box that names the log.

Not tried on Windows yet: the English and GOG builds, `--ds-maps`
with a cartridge image, a General MIDI SoundFont, and fullscreen with
Alt+Enter.

## macOS

1. Install the Xcode command line tools (`xcode-select --install`) and
   Homebrew, then `brew install sdl3 pkgconf`. The Python 3 of the
   command line tools runs the developer tools and the Discord test.
2. `make -j GAME=~/Games/Siedler2`.

Apple's make 3.81 builds it; the Makefile matches mod directories with
`mods/*/.`, because 3.81's `$(wildcard mods/*/)` also returns plain files.
Without `pkgconf` the Makefile falls back to the bundled headers and
`-lSDL3`, which does not find Homebrew's library in `/opt/homebrew/lib`.

Apple clang warns about TinySoundFont's `offsetof` replacement
(`-Wnull-pointer-subtraction`); `runtime/music.c` turns that warning off
for the header.

`mmap` gets `MEMBASE` as a hint (macOS has no `MAP_FIXED_NOREPLACE`) and
has returned exactly that address in every run so far. `discord.c` finds Discord's
socket in `$TMPDIR`. A socket path there must stay under 104 bytes, so the
stand-in for tests listens in a folder under `$TMPDIR`, not in a deep
scratch folder:

```
DC="${TMPDIR%/}/s2r-test-dc"; mkdir -p "$DC"
python3 tests/discord-standin.py "$DC" dc.log 25 &
S2R_DISCORD_DIR="$DC" build/resettlered -g $GAME --headless --nosound \
    --user-dir user --script tests/scripts/discord.txt
```

Tested on an M4 (macOS 27) with the German 1.51. Not tried yet: the
English and GOG builds, fullscreen, a General MIDI SoundFont, the real
Discord client, `--ds-maps`, and Intel Macs (x86-64 with 80-bit
`long double`, so that build takes the Linux paths apart from the window
flag). The CI builds the Intel package on a `macos-15-intel` runner and
puts it into the nightly only, until it has run on a Mac. There is no `.app` bundle; a release for players would need one,
signed or with instructions for Gatekeeper.
