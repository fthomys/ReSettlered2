#!/usr/bin/env bash
# Copies what the game module needs of this system's gcc into OUT, in gcc's own layout:
# the driver, cc1, collect2, as and ld with the libraries they load. runtime/module_tcc.c
# runs it from the folder gcc/ beside the program.
#
#   tools/gcc-bundle.sh OUT [LICENSES]
set -euo pipefail

out=${1:?usage: tools/gcc-bundle.sh OUT [LICENSES]}
licenses=${2:-}
rm -rf "$out"
mkdir -p "$out/bin" "$out/lib"

case "$(uname -s)" in
    Linux*) system=linux ;;
    MINGW*|MSYS*|CYGWIN*) system=windows ;;
    *) echo "gcc-bundle.sh: not for $(uname -s)" >&2; exit 1 ;;
esac

tool_path() {
    local file=$1
    if [ "$system" = windows ] && [[ $file != *.exe && -f $file.exe ]]; then
        file+=.exe
    fi
    readlink -f "$file"
}

compilers=$(type -aP "${GCC:-gcc}") || { echo "gcc-bundle.sh: ${GCC:-gcc} not found" >&2; exit 1; }
while IFS= read -r candidate; do
    driver=$(tool_path "$candidate")
    [[ ${driver##*/} = ccache || ${driver##*/} = ccache.exe ]] || break
done <<< "$compilers"
if [[ ${driver##*/} = ccache || ${driver##*/} = ccache.exe ]]; then
    echo "gcc-bundle.sh: only a ccache wrapper found" >&2
    exit 1
fi
prefix=$(dirname "$(dirname "$driver")")
# the driver finds cc1 and collect2 relative to itself, so they keep their path under the prefix
cc1=$("$driver" -print-prog-name=cc1)
collect2=$("$driver" -print-prog-name=collect2)
if [ $system = windows ]; then
    cc1=$(cygpath -u "$cc1")
    collect2=$(cygpath -u "$collect2")
fi
cc1=$(tool_path "$cc1")
collect2=$(tool_path "$collect2")
progdir=${cc1#"$prefix"/}
progdir=$(dirname "$progdir")
mkdir -p "$out/$progdir"

ext=
[ $system = windows ] && ext=.exe
cp "$driver" "$out/bin/gcc$ext"
cp "$cc1" "$collect2" "$out/$progdir/"
inputs=("$driver" "$cc1" "$collect2")
outputs=("$out/bin/gcc$ext" "$out/$progdir/${cc1##*/}" "$out/$progdir/${collect2##*/}")
tools=(as ld)
for t in "${tools[@]}"; do
    tool=$("$driver" "-print-prog-name=$t")
    [ "$system" != windows ] || tool=$(cygpath -u "$tool")
    if [[ $tool != */* ]]; then
        tool=$(command -v "$tool")
    fi
    tool=$(tool_path "$tool")
    cp "$tool" "$out/bin/$t$ext"
    inputs+=("$tool")
    outputs+=("$out/bin/$t$ext")
done
shipped=("${inputs[@]}")

if [ $system = windows ]; then
    # their DLLs from MSYS2's bin, found by the import tables; the module builder puts
    # gcc/bin on the PATH of what it starts, so cc1 finds them there too
    bin=${MINGW_PREFIX:-/ucrt64}/bin
    todo=("${inputs[@]}")
    while [ ${#todo[@]} -gt 0 ]; do
        file=${todo[0]}
        todo=("${todo[@]:1}")
        names=$(objdump -p "$file" | awk '/DLL Name:/ {print $3}' | tr -d '\r')
        for name in $names; do
            if [ -e "$bin/$name" ] && [ ! -e "$out/bin/$name" ]; then
                cp "$bin/$name" "$out/bin/"
                todo+=("$bin/$name")
                shipped+=("$bin/$name")
            fi
        done
    done
else
    # the shared libraries beyond the C library, in lib/, found through run paths
    for i in "${!inputs[@]}"; do
        libs=$(ldd "${inputs[i]}" | awk '/=> not found/ {print > "/dev/stderr"; missing = 1}
                                         $3 ~ /^\// {print $3} END {exit missing}')
        for lib in $libs; do
            case $(basename "$lib") in
                libc.so*|libm.so*|libdl.so*|libpthread.so*|librt.so*|ld-linux*) ;;
                *)
                    if [ ! -e "$out/lib/${lib##*/}" ]; then
                        cp -L "$lib" "$out/lib/"
                        shipped+=("$(readlink -f "$lib")")
                    fi
                    ;;
            esac
        done
        file=${outputs[i]}
        rel=$(realpath --relative-to="$(dirname "$file")" "$out/lib")
        patchelf --force-rpath --set-rpath "\$ORIGIN/$rel" "$file"
    done
fi
if [ -n "$licenses" ]; then
    "$(dirname "$0")/gcc-licenses.sh" "$system" "$licenses" "${shipped[@]}"
fi
echo "gcc-bundle.sh: $(du -sh "$out" | cut -f1) in $out"
