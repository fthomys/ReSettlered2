#!/usr/bin/env bash
set -euo pipefail

system=$1
out=$2
shift 2
mkdir -p "$out"
declare -A packages

msys_source_licenses() (
    local name=$1 url=$2 dest=$3 scratch archive
    scratch=$(mktemp -d)
    trap 'rm -rf "$scratch"' EXIT
    curl -fsSL --retry 3 "$url" -o "$scratch/source.tar.zst"
    archive=$(tar -tf "$scratch/source.tar.zst" | awk -v name="$name" '
        $0 ~ "^mingw-w64-" name "/" name "-[^/]+[.]tar[.](xz|gz|bz2|zst)$"')
    tar -xOf "$scratch/source.tar.zst" "$archive" > "$scratch/upstream.tar"
    tar -tf "$scratch/upstream.tar" > "$scratch/files"
    local -a notices
    mapfile -t notices < <(awk -F/ 'NF == 2 && $2 ~ /^(COPYING|LICENSE|COPYRIGHT)([.]|$)/' "$scratch/files")
    if [ "${#notices[@]}" -eq 0 ]; then
        echo "gcc-licenses.sh: no licence files in $url" >&2
        exit 1
    fi
    tar -xf "$scratch/upstream.tar" -C "$dest" --strip-components=1 -- "${notices[@]}"
)

msys_notice() {
    local package=$1 name version base dest path relative url files found=
    name=${package#mingw-w64-ucrt-x86_64-}
    version=$(pacman -Q "$package")
    version=${version#* }
    base=$name
    case $name in
        libgcc|libstdc++) base=gcc ;;
        libwinpthread) base=winpthreads ;;
        gettext-runtime) base="gettext" ;;
    esac
    url=https://repo.msys2.org/mingw/sources/mingw-w64-$base-${version#*:}.src.tar.zst
    dest=$out/$name
    mkdir -p "$dest"
    files=$(pacman -Qlq "$package")
    while IFS= read -r path; do
        if [[ $path = */share/licenses/* && -f $path ]]; then
            relative=${path#*/share/licenses/}
            mkdir -p "$dest/${relative%/*}"
            cp -L "$path" "$dest/$relative"
            found=1
        fi
    done <<< "$files"
    if [ -z "$found" ]; then
        msys_source_licenses "$name" "$url" "$dest"
    fi
    printf '%s %s\n  %s\n' "$package" "$version" "$url"
}

deb_owner() {
    local file=$1 owner
    if ! owner=$(dpkg-query -S "$file" 2>/dev/null); then
        # Older dpkg databases can still record the library below /lib.
        owner=$(dpkg-query -S "${file#/usr}")
    fi
    printf '%s\n' "${owner%%: *}"
}

deb_notice() {
    local package=$1 metadata version source source_version vendor url
    metadata=$(dpkg-query -W -f='${Version} ${source:Package} ${source:Version}' "$package")
    read -r version source source_version <<< "$metadata"
    cp -L "/usr/share/doc/${package%%:*}/copyright" "$out/${package%%:*}.copyright"
    vendor=$(dpkg-vendor --query Vendor)
    case $vendor in
        Ubuntu) url=https://launchpad.net/ubuntu/+source/$source/$source_version ;;
        Debian) url=https://snapshot.debian.org/package/$source/$source_version/ ;;
        *) echo "gcc-licenses.sh: unsupported Debian package vendor $vendor" >&2; return 1 ;;
    esac
    printf '%s %s\n  %s\n' "$package" "$version" "$url"
}

rpm_notice() {
    local package=$1 metadata version source release source_version name dest files path found=
    metadata=$(rpm -q --qf '%{VERSION}-%{RELEASE} %{SOURCERPM}\n' "$package")
    read -r version source <<< "$metadata"
    source_version=${source%.src.rpm}
    release=${source_version##*-}
    source_version=${source_version%-*}
    name=${source_version%-*}
    source_version=${source_version##*-}
    dest=$out/$package
    mkdir -p "$dest"
    files=$(rpm -q --licensefiles "$package")
    if [ -z "$files" ] && [ "$name" != "$package" ]; then
        # Fedora split packages can depend on a common licence package.
        files=$(rpm -q --licensefiles "$name")
    fi
    while IFS= read -r path; do
        if [ -f "$path" ]; then
            cp -L "$path" "$dest/"
            found=1
        fi
    done <<< "$files"
    if [ -z "$found" ]; then
        echo "gcc-licenses.sh: no installed licence files for $package" >&2
        return 1
    fi
    printf '%s %s\n  https://kojipkgs.fedoraproject.org/packages/%s/%s/%s/src/%s\n' \
        "$package" "$version" "$name" "$source_version" "$release" "$source"
}

if [ "$system" = windows ]; then
    owner() { pacman -Qoq -- "$1"; }
    notice=msys_notice
elif command -v dpkg-query >/dev/null && [ -f /var/lib/dpkg/status ]; then
    owner() { deb_owner "$1"; }
    notice=deb_notice
elif command -v rpm >/dev/null && [ -n "$(rpm -E '%{?fedora}')" ]; then
    owner() { rpm -qf --qf '%{NAME}\n' "$1"; }
    notice=rpm_notice
else
    echo "gcc-licenses.sh: no supported package database" >&2
    exit 1
fi

for file in "$@"; do
    package=$(owner "$file")
    packages["$package"]=1
done

{
    printf 'Toolchain packages and exact source releases\n\n'
    printf '%s\n' "${!packages[@]}" | LC_ALL=C sort | while IFS= read -r package; do
        "$notice" "$package"
    done
} > "$out/sources.txt"
