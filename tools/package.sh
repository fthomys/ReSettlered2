#!/usr/bin/env bash
# Packs the launcher program (make tcc) for players, on the system it runs
# on; the CI runs it (.github/workflows/build.yml), and it works the same
# on a developer's machine.
#
#   tools/package.sh VERSION [OUTDIR]
#
#   Linux    OUTDIR/ReSettlered2-VERSION-linux-x86_64.AppImage and .tar.gz
#            (appimagetool from $APPIMAGETOOL or the PATH)
#   macOS    OUTDIR/ReSettlered2-VERSION-macos-ARCH.dmg (arm64 or x86_64), and
#            the same app in a .zip, which is what RecompLauncher installs
#   Windows  OUTDIR/ReSettlered2/ and OUTDIR/ReSettlered2-VERSION-windows-x86_64.zip
#            (MSYS2; the CI makes the installer from the folder with Inno Setup)
#
# Only the launcher program goes in, which holds no code of the game: the
# player's S2.EXE is translated on their machine. Never pack the program of
# a plain make, it carries a translated game. On Linux and Windows this
# system's gcc comes along (tools/gcc-bundle.sh), which builds the game
# module on the player's machine (docs/launcher.md, "The GCC module").
# recomplauncher.json lies at the top of every package but the DMG, where
# RecompLauncher looks for it (docs/launcher.md, "RecompLauncher").
set -euo pipefail

version=${1:?usage: tools/package.sh VERSION [OUTDIR]}
# The version goes into file names, sed replacements and Info.plist's XML
# (v1.2.3, nightly-20261208-abc1234, abc1234+ for uncommitted changes)
[[ $version =~ ^[A-Za-z0-9._+-]+$ ]] ||
    { echo "package.sh: the version may hold letters, digits and . _ + - only: $version" >&2; exit 1; }
out=${2:-dist}
root=$(cd "$(dirname "$0")/.." && pwd)
build=${BUILD:-$root/build}
mkdir -p "$out"
out=$(cd "$out" && pwd)
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT

case "$(uname -s)" in
    Linux*) system=linux ;;
    Darwin*) system=macos ;;
    MINGW*|MSYS*|CYGWIN*) system=windows ;;
    *) echo "package.sh: unknown system $(uname -s)" >&2; exit 1 ;;
esac
exe=$build/resettlered-tcc
[ "$system" = windows ] && exe=$exe.exe
for f in "$exe" "$build/tcc/.stamp"; do
    [ -e "$f" ] || { echo "package.sh: $f missing; run make tcc first" >&2; exit 1; }
done

# what the program reads next to itself (platform_base_dir)
resources() {
    cp -R "$build/tcc" "$1/"
    rm -f "$1/tcc/.stamp"
    mkdir -p "$1/maps"
    cp "$root"/maps/*.SWD "$1/maps/" 2>/dev/null || true
}

# The licenses of ReSettlered II and of everything built into the program:
# the binary licenses ask for their texts to come along.
licenses() {
    local d=$1/licenses
    mkdir -p "$d"
    cp "$root/LICENSE" "$d/ReSettlered2-GPL-3.txt"
    cp "$root/third_party/SDL3/LICENSE.txt" "$d/SDL3-zlib.txt"
    cp "$root/third_party/tinycc/COPYING" "$d/TinyCC-LGPL-2.1.txt"
    cp "$root/third_party/tinycc/RELICENSING" "$d/TinyCC-RELICENSING.txt"
    cp "$root/third_party/nuked-opl3/LICENSE" "$d/Nuked-OPL3-LGPL-2.1.txt"
    cp "$root/third_party/capstone/LICENSE.TXT" "$d/Capstone-BSD.txt"
    cp "$root/third_party/capstone/LICENSE_LLVM.TXT" "$d/Capstone-LLVM.txt"
    cp "$root/third_party/alegreyasans/OFL.txt" "$d/AlegreyaSans-OFL.txt"
    cp "$root/third_party/unifrakturcook/OFL.txt" "$d/UnifrakturCook-OFL.txt"
    cp "$root/third_party/cinzel/OFL.txt" "$d/Cinzel-OFL.txt"
    sed -n '/LICENSE (MIT)/,/^\*\//p' "$root/third_party/tsf/tsf.h" > "$d/TinySoundFont-MIT.txt"
    sed -n '/^This software is available under 2 licenses/,$p' "$root/third_party/stb/stb_truetype.h" \
        > "$d/stb_truetype.txt"
    cat > "$d/README.txt" <<EOF
ReSettlered II is under the GNU General Public License 3 or later. Built into
it: SDL3 (zlib), TinyCC as libtcc (LGPL 2.1 or later), Nuked OPL3 (LGPL 2.1
or later), Capstone (BSD, with tables under the LLVM license), TinySoundFont
(MIT), stb_truetype (public domain or MIT), and the fonts Alegreya Sans,
Cinzel and UnifrakturCook (SIL Open Font License 1.1). The source code of all
of them, with the changes ReSettlered II made, is at
https://github.com/fthomys/ReSettlered2
EOF
    if [ -d "$d/gcc" ]; then
        cat >> "$d/README.txt" <<EOF

The gcc/ folder beside the program contains GCC, GNU binutils and the
libraries they need. See gcc/sources.txt in this directory for the packaged
versions and their source downloads, including the distribution patches.
The licence notices are in the same folder as that list.
EOF
    fi
}

# GCC and binutils of this system for the game module (runtime/module_tcc.c),
# their licences and sources into licenses/gcc; a small module built with
# them the way the program builds the game's shows that the bundle works
bundle_gcc() (
    local dir=$1 bin=$1/gcc/bin smoke suffix=so gcc=$1/gcc/bin/gcc prefix
    local -a compile_flags=(-fPIC) link_flags=(-Wl,-Bsymbolic)
    "$root/tools/gcc-bundle.sh" "$dir/gcc" "$dir/licenses/gcc"
    smoke=$(mktemp -d)
    trap 'rm -rf "$smoke"' EXIT
    cd "$smoke"
    unset LD_LIBRARY_PATH
    prefix=$bin
    printf 'int smoke(void) { return 42; }
' > smoke.c
    if [ "$system" = windows ]; then
        gcc=$gcc.exe
        prefix=$(cygpath -m "$bin")
        suffix=dll
        compile_flags=()
        printf 'int __stdcall DllMainCRTStartup(void *d, unsigned r, void *x) { return 1; }
' >> smoke.c
        link_flags=(-Wl,-e,DllMainCRTStartup)
    fi
    PATH="$bin" "$gcc" "-B$prefix/" -nostdinc -O2 "${compile_flags[@]}" -c smoke.c -o smoke.o
    PATH="$bin" "$gcc" "-B$prefix/" -nostdlib -shared -fno-use-linker-plugin "${link_flags[@]}"         -o "smoke.$suffix" smoke.o
)

readme() {
    sed "s/@VERSION@/$version/" "$root/packaging/README.txt" > "$1"
}

case $system in
linux)
    app=$stage/ReSettlered2.AppDir
    mkdir -p "$app/usr/bin" "$app/usr/lib" "$app/usr/share/applications" \
        "$app/usr/share/icons/hicolor/256x256/apps" "$app/usr/share/doc/resettlered2"
    cp "$exe" "$app/usr/bin/resettlered2"
    resources "$app/usr/bin"
    bundle_gcc "$app/usr/bin"
    # the licences go with the others into the documentation
    mkdir -p "$app/usr/share/doc/resettlered2/licenses"
    mv "$app/usr/bin/licenses/gcc" "$app/usr/share/doc/resettlered2/licenses/gcc"
    rmdir "$app/usr/bin/licenses"
    licenses "$app/usr/share/doc/resettlered2"
    readme "$app/usr/share/doc/resettlered2/README.txt"
    # SDL3 comes along, found through the program's run path
    sdl=$(ldd "$exe" | awk '/libSDL3/ {print $3; exit}')
    [ -n "$sdl" ] || { echo "package.sh: the program does not link libSDL3" >&2; exit 1; }
    cp -L "$sdl" "$app/usr/lib/$(basename "$sdl")"
    patchelf --set-rpath '$ORIGIN/../lib' "$app/usr/bin/resettlered2"
    cp "$root/packaging/linux/resettlered2.desktop" "$app/usr/share/applications/"
    cp "$root/packaging/linux/resettlered2.desktop" "$app/"
    cp "$root/assets/icon-256.png" "$app/usr/share/icons/hicolor/256x256/apps/resettlered2.png"
    cp "$root/assets/icon-256.png" "$app/resettlered2.png"
    ln -s usr/bin/resettlered2 "$app/AppRun"
    cp "$root/recomplauncher.json" "$app/"
    # appimagetool is an AppImage itself; extracting it needs no FUSE
    ARCH=x86_64 APPIMAGE_EXTRACT_AND_RUN=1 "${APPIMAGETOOL:-appimagetool}" --no-appstream \
        "$app" "$out/ReSettlered2-$version-linux-x86_64.AppImage"

    # The same program as a folder to unpack anywhere, for systems without
    # FUSE or players who want no AppImage; SDL3 sits in lib/ beside it.
    dir=$stage/tgz/ReSettlered2
    mkdir -p "$dir/lib"
    cp "$exe" "$dir/resettlered2"
    resources "$dir"
    bundle_gcc "$dir"
    licenses "$dir"
    readme "$dir/README.txt"
    cp -L "$sdl" "$dir/lib/$(basename "$sdl")"
    patchelf --set-rpath '$ORIGIN/lib' "$dir/resettlered2"
    cp "$root/packaging/linux/resettlered2.desktop" "$dir/"
    cp "$root/assets/icon-256.png" "$dir/resettlered2.png"
    cp "$root/recomplauncher.json" "$dir/"
    tar -C "$stage/tgz" -czf "$out/ReSettlered2-$version-linux-x86_64.tar.gz" ReSettlered2
    ;;
macos)
    app=$stage/dmg/ReSettlered2.app
    mkdir -p "$app/Contents/MacOS" "$app/Contents/Resources" "$app/Contents/Frameworks"
    cp "$exe" "$app/Contents/MacOS/ReSettlered2"
    # SDL_GetBasePath is Contents/Resources in an app
    resources "$app/Contents/Resources"
    licenses "$app/Contents/Resources"
    cp "$root/assets/icon.icns" "$app/Contents/Resources/ReSettlered2.icns"
    short=${version#v}
    [[ $short =~ ^[0-9]+(\.[0-9]+)*$ ]] || short=0.0.0
    sed -e "s/@VERSION@/$version/" -e "s/@SHORT_VERSION@/$short/" \
        "$root/packaging/macos/Info.plist" > "$app/Contents/Info.plist"
    # SDL3 goes into Frameworks, and the program looks for it there
    dep=$(otool -L "$exe" | awk '/libSDL3/ {print $1; exit}')
    [ -n "$dep" ] || { echo "package.sh: the program does not link libSDL3" >&2; exit 1; }
    lib=$(basename "$dep")
    src=$(pkg-config --variable=libdir sdl3)/$lib
    cp -L "$src" "$app/Contents/Frameworks/$lib"
    chmod u+w "$app/Contents/Frameworks/$lib"
    install_name_tool -id "@executable_path/../Frameworks/$lib" "$app/Contents/Frameworks/$lib"
    install_name_tool -change "$dep" "@executable_path/../Frameworks/$lib" "$app/Contents/MacOS/ReSettlered2"
    # changed binaries need a signature again on Apple Silicon; ad hoc,
    # as there is no developer account (docs/launcher.md)
    codesign --force --sign - "$app/Contents/Frameworks/$lib"
    codesign --force --sign - "$app"
    readme "$stage/dmg/README.txt"
    mkdir "$stage/zip"
    cp -R "$app" "$stage/dmg/README.txt" "$root/recomplauncher.json" "$stage/zip/"
    zip=$out/ReSettlered2-$version-macos-$(uname -m).zip
    rm -f "$zip"
    ditto -c -k --norsrc "$stage/zip" "$zip"
    ln -s /Applications "$stage/dmg/Applications"
    hdiutil create -volname "ReSettlered II" -srcfolder "$stage/dmg" -ov -format UDZO \
        "$out/ReSettlered2-$version-macos-$(uname -m).dmg"
    ;;
windows)
    dir=$out/ReSettlered2
    rm -rf "$dir"
    mkdir -p "$dir"
    cp "$exe" "$dir/ReSettlered2.exe"
    # SDL3 and whatever else of MSYS2 the program needs, read from the
    # import tables (ldd starts the program and printed no MSYS2 paths in
    # the CI); the DLLs Windows has itself are not in MSYS2's bin
    bin=${MINGW_PREFIX:-/ucrt64}/bin
    todo=("$exe")
    while [ ${#todo[@]} -gt 0 ]; do
        file=${todo[0]}
        todo=("${todo[@]:1}")
        for name in $(objdump -p "$file" | awk '/DLL Name:/ {print $3}' | tr -d '\r'); do
            if [ -e "$bin/$name" ] && [ ! -e "$dir/$name" ]; then
                cp "$bin/$name" "$dir/"
                todo+=("$bin/$name")
            fi
        done
    done
    [ -e "$dir/SDL3.dll" ] || { echo "package.sh: SDL3.dll not found in $bin" >&2; exit 1; }
    echo "package.sh: DLLs: $(cd "$dir" && ls *.dll | tr '\n' ' ')"
    resources "$dir"
    bundle_gcc "$dir"
    licenses "$dir"
    readme "$dir/README.txt"
    cp "$root/recomplauncher.json" "$dir/"
    (cd "$out" && rm -f "ReSettlered2-$version-windows-x86_64.zip" &&
        zip -qr "ReSettlered2-$version-windows-x86_64.zip" ReSettlered2)
    ;;
esac
echo "package.sh: $(ls "$out")"
