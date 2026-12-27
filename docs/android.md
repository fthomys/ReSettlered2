# Android (early test)

The launcher build (`make tcc`) also runs as an Android app. As on the
desktop, the APK holds no code of the game: the app translates the
player's `S2.EXE` on the device and builds it with the bundled clang and
lld into `gen/gcc/game.so` at `-O2`, with TinyCC as the fallback. It runs
on arm64 devices, a Samsung Galaxy S26 Ultra (Android 17) and a Galaxy
Tab S11: the launcher, the import, the clang build and the game; and in
the Android Studio emulator (Pixel 9 Pro image, Android 17, x86_64, 16 KiB
pages). What is open is in the
[roadmap](roadmap.md#android).

## Building

Needs the Android SDK with NDK 30.0.16248370, CMake 4.1.2 and the Android
37 platform, plus a JDK 17 or later. `tools/android.sh` finds them where
Android Studio puts them, or through `ANDROID_HOME` and `JAVA_HOME`; on
Windows it runs in the MSYS2 UCRT64 shell like `make`.

```
tools/android.sh x86_64              # emulator only; the default is x86_64,arm64-v8a
adb install -r build/android/gradle/app/outputs/apk/debug/app-x86_64-debug.apk
```

The script has make build what the app shares with the desktop launcher
(`build/tcc/`, the fonts and icon as C, `version.h`), fetches SDL3's
source and Termux's `clang`, `lld` and their libraries
(`tools/android-clang.py`, licence notices in `assets/licenses/clang/`),
and builds `android/` with Gradle (plugin 9.5.3, Gradle 9.9.3).
Everything generated stays under `build/`. `VERSION`, `VERSION_CODE` and
`BUILD_TYPE=release` set the version name, the code and a release build.

`libmain.so` and SDL3 are built with `-O2` in debug APKs too.
`useLegacyPackaging` makes Android extract `libclang.so`, `liblld.so` and
their libraries into `nativeLibraryDir`, where Android 10 and later allow
running them.

## Releases and updates

The CI builds one APK per ABI (`-android-arm64.apk` for phones,
`-android-x86_64.apk` for emulators) and a universal `-android.apk` for
updaters of older builds. Nightlies and tags are release builds, so no
published APK is debuggable. Both share the keystore in `S2R_KEYSTORE`, in
the CI the secrets `ANDROID_KEYSTORE` (base64 of a `.jks`, key alias
`resettlered`) and `ANDROID_KEYSTORE_PASSWORD`. Android installs an update
only over an app signed with the same key, so a fork without the secrets
has to uninstall each nightly before the next.

Gradle's downloads are cached between CI runs (`~/.gradle`). When Maven
Central still answers 429 (too many requests from the runners), the job
waits a minute and builds again, at most three times.

The version code is the CI's run number, so any newer build installs over
any older one. To go back:

1. Remove the app and tick "keep app data" (the manifest sets
   `hasFragileUserData`, which makes Android offer it).
2. Install the older APK. It finds the data folder as the newer one left
   it and says once that it is older than the build that ran last.

With a cable, `adb install -r -d app.apk` does it in one step, for debug
APKs only.

The update check goes through Java's HTTPS (`fetch` in
`ResettleredActivity`), since an app has no curl. The update button opens
the APK in the browser; tapping the download installs it over the app. The
check does not run when RecompLauncher opened the app, and needs only the INTERNET permission; the one other permission the app
asks for is the access to all files of the [data folder](#data-folder).

## Data folder

Saved games, settings, the log, SoundFonts and the maps and music of Die
Siedler DS go into a folder in shared storage that the player chooses at
the first start, so a file manager or a computer over USB reaches them
([what is where](../README.md#where-your-saves-logs-and-settings-are)).
The copy of the game, its translation and what the APK brings (`game/`,
`gen/`, `tcc/`, `maps/`) stay in internal storage: shared storage cannot
run code, and any app with access to all files could change it there.

| On the page | What happens |
|---|---|
| **Use this folder** | takes the folder shown, `Documents/ReSettlered2` unless one was chosen before |
| **Other folder…** | Android's folder picker, for a folder on the device's own storage |
| **Keep in the app…** | a warning (no file manager reaches the data, clearing the app's data deletes it), then everything stays in internal storage |
| **Tools**, **Change data folder…** | the same page later; Tools names the folder |

- Writing there with plain paths needs **All files access**
  (`MANAGE_EXTERNAL_STORAGE`), on Android 10 the storage permission with
  `requestLegacyExternalStorage`. The launcher opens Android's page for
  it; kept in the app, nothing is asked.
- A folder is taken if it is empty or holds `settings.ini` or
  `resettlered.log` from an earlier use, so a reinstalled app finds its
  data again.
- Choosing moves what the old place holds into the new one: internal
  storage at the first start (also after an update from a build without
  the data folder), the previous folder later. `settings.ini` goes first,
  a file the new folder has already stays and so does its old copy, and
  copied files keep their times. The running log moves along; an emptied
  old folder is removed.
- `data-folder.txt` in internal storage names the folder. When it can no
  longer be written (access withdrawn, card removed), the launcher shows
  the page again with the folder in red, and its files stay where they
  are.
- What stays in internal storage is listed in `runtime/android.c`;
  `user_app_dir()` in `runtime/userdata.c` is where the copy and the
  translation go on every system.

## How it differs from the desktop

| Area | On Android |
|---|---|
| Processes | An app cannot start itself: the recompiler runs on the launcher's thread, Play runs the game in the same process, and when the game ends the app ends. If the game gave up with an error, a message box shows its error lines first (`dos_game_error`), which the launcher window does elsewhere. `settings_load` keeps each key once, since the game reads `settings.ini` a second time in that process. |
| Files | `tcc/` and `maps/` come as APK assets; `runtime/android.c` copies them into internal storage when the APK changes. The [data folder](#data-folder) is in shared storage. |
| Game folder | SDL has no folder dialog here. `pickGameFolder` opens the system's picker, copies the game's own files and folders (`GAME_PARTS`, not GOG's 279 MB CD image) into `import/game` in internal storage and hands that to the usual install; the launcher deletes it afterwards. The app's cache is no place for it, since Android empties that when storage runs low. The picker refuses the top of the storage and `Download` itself. `.nds` and map files arrive as `content://` addresses, which the launcher copies into `import/` first. |
| Compiler | `libclang.so` and `liblld.so` run from `nativeLibraryDir` through `fork` and `execve` (SDL has no process support on Android), with `$ORIGIN` runpaths and unversioned library names. lld links with `-flavor gnu -shared -Bsymbolic -z max-page-size=16384` against `libmain.so`, and `game.so` is made read-only before `dlopen`. |
| x87 registers | `double`: Android's `long double` has 128 bits in software and TinyCC's x86-64 one 80. `long double` literals are cast to `fpreg`, so clang on arm64 calls no software-float helpers. |
| Guest memory | At 64 GiB (`MEMBASE` 0x1000000000) on arm64, since phone kernels give a process 39 bits of address space |
| Window | Fullscreen and landscape. `appCategory="game"` in the manifest keeps it landscape on tablets, where Android 16 and later ignore the orientation of other apps; a split screen can still have any shape. Held upright, such a tablet shows "Turn your tablet" instead of the launcher and the game (`isUpright` in the activity, `hud_turn_hint`). The log also goes to logcat under the tag `ReSettlered`. |
| Screen size | Dynamic resolution with an automatic UI scale aims at 480 lines as wide as the screen. The resolution menu lists percentage scales instead of the 4:3 sizes; the width is the screen's at every start, rounded down to 8 pixels. |
| Menus | The 640x480 pictures sit in the middle; the sides show them blurred and darkened. |
| Touch (`runtime/touch.c`) | A tap is a left click; holding still or tapping with two fingers a right click; one finger scrolls the map; pinching zooms. |
| Speed and Pause (`runtime/hud.c`) | The two keys a phone lacks (V and P) are half-transparent buttons in the top right corner. |
| Back | Escape, in the launcher and in the game |
| Background | The game thread stops while the app is off screen or a tablet is held upright, so no game time passes. |
| Launcher | The phone layout, on tablets too ([launcher.md](launcher.md#pages)). |
| SoundFont | Downloaded through Java's HTTPS or picked as a file; without one, General MIDI plays the DS music if imported, else nothing. |
| Discord | none |

## Testing with adb

A debug build takes a command line from the intent extra `args`; release
builds ignore it, since any app could start the exported activity with
`--gen` and have TinyCC compile C from that folder. Without the picker, a
test copies the game into the app's storage and imports it:

```
P=io.github.fthomys.resettlered
adb push orig /data/local/tmp/s2game
adb shell run-as $P cp -r /data/local/tmp/s2game files/import
adb shell am start -n $P/.ResettleredActivity --esa args --install,/data/user/0/$P/files/import
adb shell run-as $P rm -r files/import
adb shell am start -n $P/.ResettleredActivity          # the launcher
adb shell cat /sdcard/Documents/ReSettlered2/resettlered.log
adb shell run-as $P cat files/resettlered.log          # before the data folder is chosen
adb shell appops set --uid $P MANAGE_EXTERNAL_STORAGE default   # withdraw the access (allow grants it)
```

For the picker, `adb push orig /sdcard/Download/S2GOLD` puts the game where
it can be chosen; a folder the adb shell creates under
`/sdcard/Android/data/$P/` is not readable by the app. Nothing runs while
the phone is locked: SDL waits for a surface. From MSYS, adb needs
`MSYS_NO_PATHCONV=1`.
