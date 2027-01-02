# Porting

Linux and Windows 11 on x86-64 and macOS on Apple Silicon are tested;
Android is in [android.md](android.md). This page lists what ties the code
to a platform.

## What every port needs

- A 64-bit little-endian host. Guest memory is one 4 GiB + 64 KiB
  reservation at the fixed host address `MEMBASE` (0x100000000000), so a
  guest pointer is an offset into it (`runtime/cpu.h`). That address is in
  the user address space of 64-bit Windows 8.1 and later and of macOS on
  Intel and Apple Silicon.
- x87 registers in `fpreg`. `long double` on x86-64 Linux and macOS,
  the guest's own 80-bit format; `double` everywhere else, Windows
  included, where `FLD80`/`FST80` convert. The runtime and the code TinyCC
  compiles must agree on the layout of `cpu`, and MinGW's `long double` has
  80 bits where TinyCC's on Windows has 64. The game barely uses the FPU;
  the 80-bit operands are spills in Watcom's maths library, which a
  `double` survives.
- GNU C. The generated code and the runtime use `__attribute__`,
  `__builtin_expect`, weak symbols and `-fwrapv`/`-fno-strict-aliasing`.
  GCC or Clang, not MSVC.

## Platform-specific code

| Place | What differs |
|---|---|
| `runtime/host_posix.c`, `host_win32.c` | The functions of `runtime/host.h`. POSIX: `mmap`, `mprotect`, pthreads, `sigaction`, `clock_gettime`. Windows: `VirtualAlloc`, `CreateThread`, a vectored exception handler for faults in guest memory, `QueryPerformanceCounter`, a high-resolution waitable timer. `host_commit` rounds to the host page size: Apple Silicon has 16 KiB pages. |
| `gen/funcs.h` | `GAME_FN` makes `f_X` a weak alias of `f_X_orig` on ELF and COFF. Mach-O has no aliases, so on macOS `f_X` is a hidden weak function that jumps to `f_X_orig`. |
| `gen/imagedata.S` | Section and symbol names for ELF, COFF and Mach-O, picked by the preprocessor, so `gen/` does not depend on the system that wrote it |
| `gen/files.mk` | Written with `/` and LF on every host; `GEN_FILES` lists the sources by name for the TinyCC build, whose path may hold a space |
| `runtime/platform_sdl.c` | The window asks for `SDL_WINDOW_HIGH_PIXEL_DENSITY`, and the desktop size is the display mode times its pixel density, so it draws at full resolution on a Retina screen and on a scaled Wayland desktop. On Windows and X11 both change nothing |
| `runtime/dos.c` | MinGW's `mkdir` takes no mode; `localtime_r` needs `-D_POSIX_THREAD_SAFE_FUNCTIONS` |
| `packaging/windows/resettlered.manifest` | Sets the process code page to UTF-8 (Windows 10 1903 and later). SDL hands out UTF-8 paths, while `fopen`, `open`, `opendir` and `argv` use the ANSI code page; a user name such as `Jürgen` broke the data folder without it. |
| `runtime/discord.c` | A Unix domain socket `discord-ipc-N` in `$XDG_RUNTIME_DIR`, `$TMPDIR` or `/tmp`, or on Windows the named pipe `\\.\pipe\discord-ipc-N` |
| `runtime/music.c` | SoundFonts are listed and loaded through SDL, which takes UTF-8 paths on Windows |
| `Makefile` | Windows is recognised by the compiler's target (`$(CC) -dumpmachine` contains `mingw`), not by `$(OS)`. There it builds `host_win32.c`, names the program `resettlered.exe` and copies `SDL3.dll` into `build/`. |

The rest goes through SDL3 (windows, rendering, input, audio, the data and
Pictures folders). `platform_sdl.c` runs the event loop on the main
thread, which macOS requires.

## Windows with MSYS2

1. `winget install MSYS2.MSYS2`, then in the **MSYS2 UCRT64** shell:
   ```
   pacman -S --needed make diffutils git zip mingw-w64-ucrt-x86_64-gcc \
       mingw-w64-ucrt-x86_64-sdl3 mingw-w64-ucrt-x86_64-pkgconf mingw-w64-ucrt-x86_64-python
   git config --global core.autocrlf false
   ```
2. `make -j GAME=/c/Games/Siedler2`, or `make -j tcc` for the launcher.

From PowerShell or another shell:
`MSYSTEM=UCRT64 /c/msys64/usr/bin/bash.exe -lc "cd /c/path/to/checkout && make -j tcc"`.

`diffutils` brings `cmp`, which the Makefile uses for stamp files; without
`git` the main menu shows the revision `dev`. Keep `core.autocrlf` off: a
CRLF checkout looks changed to MSYS2's git, which gives the program a `+`
revision and makes it translate at every start.

SDL3's pkg-config adds `-mwindows`, so the program is a GUI program with no
console. Started from an MSYS2 shell it still logs there; started from
Explorer the log goes to `resettlered.log` in the data folder, and a fatal
error opens a message box. GOG's installer unpacks with `innoextract
--gog` (MSYS2 package `mingw-w64-ucrt-x86_64-innoextract`).

## macOS

1. `xcode-select --install`, then `brew install sdl3 pkgconf`.
2. `make -j GAME=~/Games/Siedler2`. On Apple Silicon this builds a native
   ARM64 program.

Apple's make 3.81 works; the Makefile matches mod folders with `mods/*/.`,
because 3.81's `$(wildcard mods/*/)` also returns plain files. Without
`pkgconf` the build does not find Homebrew's library in
`/opt/homebrew/lib`. `mmap` gets `MEMBASE` as a hint, since macOS has no
`MAP_FIXED_NOREPLACE`, and has returned that address in every run.

The Option key is Alt: Option+Enter switches to fullscreen. On a Retina
screen 200% in the resolution menu is the size 100% has elsewhere.

A socket path must stay under 104 bytes, so the Discord stand-in listens
under `$TMPDIR`:

```
DC="${TMPDIR%/}/s2r-test-dc"; mkdir -p "$DC"
python3 tests/discord-standin.py "$DC" dc.log 25 &
S2R_DISCORD_DIR="$DC" build/resettlered -g $GAME --headless --nosound \
    --user-dir user --script tests/scripts/discord.txt
```

Intel Macs take the Linux paths (80-bit `long double`) apart from the
window flag; the CI builds their DMG, which has not run on a Mac yet. The
launcher on macOS has no bundled compiler and runs the game on TinyCC
([launcher.md](launcher.md#compiling-the-game)).
