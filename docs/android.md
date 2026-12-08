# Android (early test)

The launcher build (`make tcc`) also runs as an Android app. It works the
same way as on the desktop: the APK holds no code of the game. The app
translates the player's `S2.EXE` on the device and compiles it with the
bundled Termux Clang and LLD into `gen/gcc/game.so` with `-O2` (falling
back to TinyCC if that fails). Tested on the Android Studio emulator (Pixel 9 Pro
image, Android 17, x86_64, 16 KiB pages): importing through the folder
picker, launcher, translation, title, main menu and a free game with
sound, the touch gestures, back and the pause in the background. On an
arm64 phone (Galaxy S26 Ultra, Android 17) the launcher and the import
work; the game itself has not been checked there since the arm64 fixes.

## Building

Needs the Android SDK with NDK 30.0.16248370, CMake 4.1.2 and the
Android 37 platform, plus a JDK (17 or later). The Android Gradle plugin
is 9.5.3; it needs Gradle 9.6 or later, newer than the wrapper in SDL's
source, so `tools/android.sh` points that wrapper at Gradle 9.9.3.
`tools/android.sh` looks for both where Android Studio puts them, or
uses `ANDROID_HOME` and `JAVA_HOME`. On Windows, run it in the MSYS2
UCRT64 shell like `make`:

```
tools/android.sh x86_64              # emulator only; default x86_64,arm64-v8a
adb install -r build/android/gradle/app/outputs/apk/debug/app-x86_64-debug.apk
```

The script has make build the files the app shares with the desktop
launcher (`build/tcc/`, the fonts and icon as C, `version.h`), none of
which needs SDL on the build machine. It then fetches SDL3's source into
`build/android/`, fetches Termux's `clang`, `lld` and their shared
libraries for the chosen ABIs via `tools/android-clang.py` (with their
licence notices in `assets/licenses/clang/`), and builds `android/`
with Gradle. Everything generated stays under `build/`. `VERSION` and
`VERSION_CODE` set the app's version name and code (default: the git
revision and 1), and `BUILD_TYPE=release` builds a release APK instead
of a debug one.

Both `libmain.so` and `SDL3-shared` are built with `-O2` even in debug
APKs (`android/app/CMakeLists.txt`). `android/app/build.gradle` enables
`useLegacyPackaging` so Android compresses the `.so` files in the APK and
extracts `libclang.so`, `liblld.so` and their shared libraries into
`nativeLibraryDir`, where Android 10+ allows executing them.

The CI's `android` job builds one split APK per ABI
(`ReSettlered2-<version>-android-arm64.apk` for phones and
`ReSettlered2-<version>-android-x86_64.apk` for emulators, plus a
universal `-android.apk` for updates from older builds) into the
nightly and the releases, and the launcher's update check picks the
matching file for its architecture. Nightlies and `v*` tags are both
release builds: a debug build is debuggable, so with adb `run-as` reads
the app's data (saved games, the copy of the game, settings) and a
debugger can attach. Android installs an update only over an app
signed with the same key. Both `debug` and `release` share the keystore
in `S2R_KEYSTORE`, in the CI the secret `ANDROID_KEYSTORE` (base64 of a
`.jks` with the key alias `resettlered`, password in
`ANDROID_KEYSTORE_PASSWORD`, the same for the store and the key). Both
are set since 2026-12-06; the owner keeps the keystore. An app from
before that has the debug key and must be removed once. Without the
secrets (a fork), each nightly has to be uninstalled before the next
one goes on.

The version code is the CI's run number, which nightlies and tags count
together, so any newer build, nightly or release, installs over any
older one. Android refuses a lower version code, and nothing in the APK
changes that. To go back to an older build:

1. Remove the app and tick "keep app data" (the manifest sets
   `hasFragileUserData`, which makes Android offer it; without the tick
   the saved games and the copied game go with the app).
2. Install the older APK. It finds the data folder as the newer one left
   it, and the launcher says once that it is older than the build that
   ran last (`last_build`, docs/launcher.md).

With a cable, `adb install -r -d app.apk` does it in one step for debug
APKs, since Android lets debug builds go back. Nightlies and releases
are release builds, which need the steps above. `adb shell run-as` and
the command line below also work only with debug APKs.

## How it differs from the desktop

- **No second process.** An app cannot start itself. The recompiler runs
  on the launcher's thread (`module_translate`), and Play closes the
  launcher window and runs the game on in the same process
  (`launcher_gen_dir`). When the game ends, the app ends. The game
  reads `settings.ini` a second time in that process, so
  `settings_load` keeps each key once and lets a key read again replace
  its value. Before 1.1.3 it appended them again: `settings_get`
  then found the second copy and `settings_set` changed the first, so
  after the first game start no switch in the launcher or in the game's
  Einstellungen and Patches pages took effect, and the file kept every
  key twice. Loading such a file keeps the last line of each key, the
  value that was in effect, and the next change writes one line per key.
- **Files next to the program.** `tcc/` and `maps/` come as APK assets,
  read through Android's AssetManager. `runtime/android.c` copies them
  into the app's internal storage when the APK changes, and
  `platform_base_dir()` points there. The data folder (`SDL_GetPrefPath`)
  is in the internal storage too.
- **Choosing the game folder.** SDL has no folder dialog on Android.
  `ResettleredActivity.pickGameFolder` opens the system's picker
  (`ACTION_OPEN_DOCUMENT_TREE`), copies the chosen tree into the app's
  cache and hands that path to the launcher's usual install. Android's
  picker refuses the top of the storage and `Download` itself, so the game
  has to sit in a folder of its own, such as `Download/S2GOLD`.
- **Clang module on Android.** `tools/android-clang.py` bundles Termux's
  `clang` (`libclang.so`), `lld` (`liblld.so`) and their shared libraries
  with `$ORIGIN` runpaths and unversioned `SONAME`/`DT_NEEDED` entries in
  `jniLibs/<abi>/`. Because Android 10+ blocks executing files from the
  app's data directory, `runtime/android.c` looks up `nativeLibraryDir`
  (`android_lib_dir()`), and `runtime/module_tcc.c` runs `libclang.so`
  and `liblld.so` from there via `pipe2`, `fork` and `execve` (since
  SDL3 has no `SDL_CreateProcess` backend on Android) with
  `LD_LIBRARY_PATH` and `TMPDIR` set.
  `liblld.so` runs with `-flavor gnu -shared -Bsymbolic -z
  max-page-size=16384` against `libmain.so` so `game.so` resolves
  runtime and C library symbols from `libmain.so` and keeps 16 KiB ELF
  alignment. `game.so` is marked read-only (`0555`) before `dlopen`.
- **x87 registers as double.** Android's `long double` has 128 bits in
  software, and TinyCC's x86-64 one has 80. The runtime tells TinyCC
  `__ANDROID__` so both use `double` (`runtime/cpu.h`). `runtime/fpu.h`
  and `recomp/codegen.c` cast `long double` literals to `fpreg` before
  mixing them with `fpreg` values so Clang on arm64 emits no 128-bit
  software-float helper calls. On arm64, the TinyCC fallback still keeps
  `lib-arm64.c` for its helpers of that type.
- **Guest memory at 64 GiB on arm64.** Phone kernels give a process 39
  bits of address space, so `MEMBASE` is `0x1000000000` there instead of
  16 TiB.
- **Windows are fullscreen and landscape** (`android_window_flags`), and
  the log goes to logcat under the tag `ReSettlered` as well as to
  `resettlered.log`.
- **Screen size.** The game starts at the screen's width and 480 lines
  (`patches/s2/resolution.c`), so windows and buttons have the size the
  game drew them for and the map fills a wide phone. A size chosen in
  the game's resolution menu stays.
- **Touch** (`runtime/touch.c`): a tap is a left click, holding the
  finger still or tapping with two fingers is a right click, dragging one
  finger scrolls the map (the right-drag of the game), and pinching zooms
  (the wheel). When one of the two fingers is lifted, the other does
  nothing until it is lifted too or a new finger starts another pinch
  with it.
- **Speed and Pause** (`runtime/hud.c`): the two keys a phone lacks
  (V and P) are buttons in the top right corner, half transparent over
  the map's frame, drawn with the launcher's kit (`ui_attach`) into a
  layer of their own. Everything else is reached by touch, so the game
  has the whole screen. `hud_event` turns finger positions into game
  pixels, since the picture is drawn without SDL's logical size.
- **Menus**: they are 640x480 pictures. They sit in the middle of the
  screen, and the sides show the picture blurred and darkened instead of
  black bars. The buttons are hidden there.
- **Resolution**: by default dynamic resolution is on with auto UI scale,
  targeting 480 lines as wide as the screen. The ReSettlered II settings
  (both in the options menu and in the live overlay) expose Dynamic
  resolution, UI scale and Map scale on Android too. The game's own
  resolution menu hides the three 4:3 modes (`640x480`, `800x600`,
  `1024x768`) and lists percentage scales (`100%` to `300%` plus the
  exact 480-line auto scale when it sits between steps, e.g. `225%` on
  1080p), always at the screen's aspect ratio. Startup always selects
  mode `0x107` so an earlier 4:3 pick never sticks. A saved size keeps
  only its lines: the width is the screen's at every start, rounded down
  to 8 pixels; the few pixels left over are a stretch of the picture,
  not a border.
- **Back** is Escape, in the launcher and in the game.
- **The launcher's layout** fills the screen: its design is 400 pixels
  high and as wide as the screen (`ui_compact` in `runtime/ui.c`), with
  buttons about 9 mm high, the main menu on stone left of the game's
  picture and two columns of buttons on the pages below. Fullscreen and
  opening folders or the log are left out.
- **Background.** When the app leaves the screen the game thread stops
  (`rt_pause`) and runs on when it comes back, so no time passes in the
  game meanwhile.
- Updates: the launcher looks on GitHub like the desktop one (channel
  stable, nightly or off in Settings, "Check for updates" in Tools), but
  through Java's HTTPS (`fetch` in `ResettleredActivity`, called by
  `android_fetch`), since an app has no curl. The update button opens the
  APK's link in the browser; tapping the download installs it over the
  app, as every build has the same key. The app needs the INTERNET
  permission for this, nothing else.
- No SoundFont comes with the APK. Settings, SoundFont downloads
  GeneralUser GS through Java's HTTPS, as the update check does, or takes
  a file through the system's picker (SDL reads the content:// URI, the
  launcher copies it into the data folder); without one, General MIDI
  falls back to the music of Die Siedler DS when it is imported, else it
  is silent. FM needs none.
- No Discord.

## Testing with adb

A debug build takes a command line from the intent extra `args`.
Release builds ignore it: the activity is exported, so any app could
start it with options such as `--user-dir`, `--script` or `--gen`, the
last of which has TinyCC compile C from that folder. Without the
picker, a test copies the game into the app's storage and imports it
with `--install`:

```
P=io.github.fthomys.resettlered
adb push orig /data/local/tmp/s2game
adb shell run-as $P cp -r /data/local/tmp/s2game files/import
adb shell am start -n $P/.ResettleredActivity --esa args --install,/data/user/0/$P/files/import
adb shell run-as $P rm -r files/import
adb shell am start -n $P/.ResettleredActivity          # the launcher
adb shell run-as $P cat files/resettlered.log
```

A folder that the adb shell creates under `/sdcard/Android/data/$P/` is
not readable by the app. For the picker, `adb push orig
/sdcard/Download/S2GOLD` puts the game where it can be chosen. Nothing
runs while the phone is locked: SDL waits for a surface.

- **The `.nds` and map dialogs** answer with a `content://` address,
  which `fopen` cannot open. The launcher's worker copies it with
  `SDL_IOFromFile` (Android's ContentResolver) into `import/` in the data
  folder, under the name at the end of the address, imports that copy
  and deletes it. Tried in the emulator with the DS image: 106 maps and
  the two music pieces.

## Open

- The game on an arm64 phone
- The copy in the cache stays after the import until Android clears it
- The log on the phone is only readable with adb (`run-as`); the
  launcher cannot share it yet
- Tapping with two fingers is not tried yet: adb cannot touch with two
  fingers
- Building roads by dragging a finger, a magnifier under a held finger,
  a ring menu on building sites (the proposal's stages 2 and 3)
