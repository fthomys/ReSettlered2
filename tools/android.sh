#!/bin/sh
# Builds the Android app (docs/android.md): a debug APK by default (or release
# with BUILD_TYPE=release) for the ABIs given, x86_64 for the emulator and
# arm64-v8a for phones by default.
#
#   [BUILD_TYPE=debug|release] tools/android.sh [x86_64,arm64-v8a]
#
# Needs the Android SDK with NDK 30 and CMake 4.1.2 (ANDROID_HOME, else
# where Android Studio puts it) and a JDK (JAVA_HOME, else Android Studio's).
# make builds the files the app shares with the desktop launcher first:
# tcc/, the fonts and the icon as C, version.h; none of them needs SDL.
# VERSION (default: the git revision) and VERSION_CODE name the build.
set -e
cd "$(dirname "$0")/.."
ABIS=${1:-x86_64,arm64-v8a}
SDL_VERSION=3.4.22
OUT=build/android

if [ -z "$ANDROID_HOME" ]; then
    for d in "$LOCALAPPDATA/Android/Sdk" "$HOME/Library/Android/sdk" "$HOME/Android/Sdk"; do
        [ -d "$d" ] && ANDROID_HOME=$d && break
    done
fi
if [ -z "$JAVA_HOME" ]; then
    for d in "/c/Program Files/Android/Android Studio/jbr" \
             "/Applications/Android Studio.app/Contents/jbr/Contents/Home" \
             "/opt/android-studio/jbr"; do
        [ -d "$d" ] && JAVA_HOME=$d && break
    done
fi
[ -d "$ANDROID_HOME" ] || { echo "no Android SDK: set ANDROID_HOME"; exit 1; }
[ -d "$JAVA_HOME" ] || { echo "no JDK: set JAVA_HOME"; exit 1; }
export ANDROID_HOME JAVA_HOME

make -j build/tcc/.stamp build/fonts.c build/icon.c build/version.h

mkdir -p "$OUT"
if [ ! -d "$OUT/SDL3-$SDL_VERSION" ]; then
    curl -fsSL -o "$OUT/sdl.tar.gz" \
        "https://github.com/libsdl-org/SDL/releases/download/release-$SDL_VERSION/SDL3-$SDL_VERSION.tar.gz"
    tar xf "$OUT/sdl.tar.gz" -C "$OUT"
    rm "$OUT/sdl.tar.gz"
fi

# The assets runtime/android.c copies out of the APK; files.txt lists them
# after a stamp that differs with every build.
rm -rf "$OUT/assets"
mkdir -p "$OUT/assets"
cp -R build/tcc "$OUT/assets/tcc"
rm -f "$OUT/assets/tcc/.stamp"
mkdir -p "$OUT/assets/maps"
cp maps/*.SWD "$OUT/assets/maps/"
python3 tools/android-clang.py "$OUT" "$ABIS" "$OUT/assets/licenses/clang"
( cd "$OUT/assets"
  { echo "$(git rev-parse --short HEAD 2>/dev/null) $(date +%s)"
    find tcc maps -type f | sort; } > files.txt )

mkdir -p "$OUT/res/mipmap-xxxhdpi"
cp assets/icon-256.png "$OUT/res/mipmap-xxxhdpi/ic_launcher.png"

# SDL's source brings a Gradle wrapper; it runs from build/, so nothing of
# it goes into the repository. Its Gradle is older than the Android plugin
# in android/build.gradle needs, so the wrapper fetches GRADLE_VERSION.
GRADLE_VERSION=9.9.3
mkdir -p "$OUT/wrapper"
cp -R "$OUT/SDL3-$SDL_VERSION/android-project/gradlew" \
      "$OUT/SDL3-$SDL_VERSION/android-project/gradle" "$OUT/wrapper/"
sed -i.bak "s|gradle-[0-9.]*-bin.zip|gradle-$GRADLE_VERSION-bin.zip|" \
    "$OUT/wrapper/gradle/wrapper/gradle-wrapper.properties"
BUILD_TYPE=${BUILD_TYPE:-debug}
case "$BUILD_TYPE" in
    debug) task=assembleDebug ;;
    release) task=assembleRelease ;;
    *) echo "unknown BUILD_TYPE: $BUILD_TYPE (use debug or release)" >&2; exit 1 ;;
esac
"$OUT/wrapper/gradlew" -p android -PsdlVersion=$SDL_VERSION -Pabis="$ABIS" \
    -PappVersion="${VERSION:-$(git rev-parse --short HEAD 2>/dev/null || echo dev)}" \
    -PversionCode="${VERSION_CODE:-1}" "$task"
for abi in $(printf '%s' "$ABIS" | tr ',' ' '); do
    echo "$OUT/gradle/app/outputs/apk/$BUILD_TYPE/app-$abi-$BUILD_TYPE.apk"
done
echo "$OUT/gradle/app/outputs/apk/$BUILD_TYPE/app-universal-$BUILD_TYPE.apk"
