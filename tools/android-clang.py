#!/usr/bin/env python3
"""Fetch Termux clang and lld for Android ABIs and prepare APK jniLibs."""

import io
import os
import re
import shutil
import struct
import subprocess
import sys
import tarfile
import tempfile
import urllib.request

TERMUX_BASE = "https://packages.termux.dev/apt/termux-main/"
ABI_TO_ARCH = {
    "arm64-v8a": "aarch64",
    "x86_64": "x86_64",
}
PACKAGES = ["clang", "lld", "libllvm", "libc++", "zlib", "zstd", "libxml2", "libiconv", "libffi"]
SYSTEM_LIBS = {"libc.so", "libm.so", "libdl.so"}
LIBS_WANTED = [
    "libclang-cpp.so",
    "libLLVM.so",
    "libc++_shared.so",
    "libxml2.so",
    "libz.so",
    "libzstd.so",
    "libiconv.so",
    "libffi.so",
]


def parse_packages(path):
    """Parse an APT Packages index into a dict keyed by package name."""
    pkgs = {}
    cur = {}
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            if not line:
                if "Package" in cur:
                    pkgs[cur["Package"]] = cur
                cur = {}
            elif ":" in line and not line[0].isspace():
                k, v = line.split(":", 1)
                cur[k] = v.strip()
    if "Package" in cur:
        pkgs[cur["Package"]] = cur
    return pkgs


def download(url, dest):
    """Download url to dest atomically."""
    os.makedirs(os.path.dirname(dest), exist_ok=True)
    tmp = dest + ".part"
    urllib.request.urlretrieve(url, tmp)
    os.replace(tmp, dest)


def read_deb_tar(deb_path):
    """Return raw data.tar bytes and compression mode from a .deb archive."""
    names = subprocess.check_output(["ar", "t", deb_path], text=True).splitlines()
    for member in names:
        if member.startswith("data.tar"):
            # through a file: MinGW's ar p writes CR LF for LF into the pipe
            with tempfile.TemporaryDirectory() as tmp:
                subprocess.run(["ar", "x", os.path.abspath(deb_path), member], cwd=tmp, check=True)
                with open(os.path.join(tmp, member), "rb") as f:
                    raw = f.read()
            if member.endswith(".zst"):
                raw = subprocess.run(["zstd", "-dc"], input=raw, check=True, capture_output=True).stdout
                return raw, "r:"
            return raw, "r:*"
    raise RuntimeError(f"{deb_path}: no data.tar member")


def resolve_tar_member(members, link_name):
    """Follow symlinks inside a tar member map to the underlying regular file."""
    seen = set()
    cur = link_name.lstrip("./")
    while cur in members:
        if cur in seen:
            raise RuntimeError(f"symlink loop at {link_name}")
        seen.add(cur)
        m = members[cur]
        if m.issym() or m.islnk():
            target = m.linkname
            if target.startswith("/"):
                cur = target.lstrip("/")
            else:
                cur = os.path.normpath(os.path.join(os.path.dirname(cur), target)).replace("\\", "/")
        elif m.isfile():
            return m
        else:
            break
    raise RuntimeError(f"cannot resolve {link_name} in deb")


def read_cstr(buf, off):
    end = buf.find(b"\x00", off)
    return buf[off:end if end >= 0 else len(buf)].decode("utf-8", errors="replace")


def patch_elf(path):
    """Normalize DT_RUNPATH and versioned SONAME/NEEDED entries in-place for Android."""
    with open(path, "r+b") as f:
        data = bytearray(f.read())

        if data[:4] != b"\x7fELF" or data[4] != 2 or data[5] != 1:
            raise RuntimeError(f"{path}: expected 64-bit little-endian ELF")

        e_phoff, e_shoff = struct.unpack_from("<QQ", data, 32)
        e_phentsize, e_phnum, e_shentsize, e_shnum, _ = struct.unpack_from("<HHHHH", data, 54)

        for i in range(e_phnum):
            off = e_phoff + i * e_phentsize
            p_type, _, _, _, _, _, _, p_align = struct.unpack_from("<IIQQQQQQ", data, off)
            if p_type == 1 and p_align < 0x4000:
                raise RuntimeError(f"{path}: PT_LOAD alignment {p_align:#x} < 0x4000")

        dyn_sh = None
        dynsym_sh = None
        sections = []
        for i in range(e_shnum):
            off = e_shoff + i * e_shentsize
            sh = struct.unpack_from("<IIQQQQIIQQ", data, off)
            sections.append(sh)
            if sh[1] == 6:  # SHT_DYNAMIC
                dyn_sh = sh
            elif sh[1] == 11:  # SHT_DYNSYM
                dynsym_sh = sh

        if dyn_sh is None:
            raise RuntimeError(f"{path}: missing SHT_DYNAMIC")

        dyn_off, dyn_size, dyn_link = dyn_sh[4], dyn_sh[5], dyn_sh[6]
        str_off, str_size = sections[dyn_link][4], sections[dyn_link][5]
        dynstr = data[str_off:str_off + str_size]

        # Collect all string table offsets referenced by .dynsym and .dynamic to ensure
        # in-place truncation never clobbers a suffix shared by another entry.
        used_offsets = set()
        if dynsym_sh is not None:
            sym_off, sym_size, sym_entsize = dynsym_sh[4], dynsym_sh[5], dynsym_sh[9]
            for pos in range(sym_off, sym_off + sym_size, sym_entsize):
                used_offsets.add(struct.unpack_from("<I", data, pos)[0])

        dyn_entries = []
        for pos in range(dyn_off, dyn_off + dyn_size, 16):
            d_tag, d_val = struct.unpack_from("<qQ", data, pos)
            if d_tag == 0:
                break
            dyn_entries.append((d_tag, d_val))
            if d_tag in (1, 14, 15, 29):
                used_offsets.add(d_val)

        def replace_dynstr(val_off, new_text):
            old_text = read_cstr(dynstr, val_off)
            if old_text == new_text:
                return
            if len(new_text.encode("utf-8")) > len(old_text.encode("utf-8")):
                raise RuntimeError(f"{path}: '{new_text}' longer than '{old_text}'")
            for other in used_offsets:
                if val_off < other <= val_off + len(old_text):
                    raise RuntimeError(f"{path}: shared dynstr suffix at {other}")
            encoded = new_text.encode("utf-8")
            pad = len(old_text.encode("utf-8")) - len(encoded)
            data[str_off + val_off:str_off + val_off + len(encoded) + pad] = encoded + b"\x00" * pad

        needed = []
        for d_tag, d_val in dyn_entries:
            if d_tag in (15, 29):  # DT_RPATH / DT_RUNPATH
                replace_dynstr(d_val, "$ORIGIN")
            elif d_tag in (1, 14):  # DT_NEEDED / DT_SONAME
                name = read_cstr(dynstr, d_val)
                if name.startswith("lib") and ".so." in name:
                    name = name[:name.index(".so.") + 3]
                    replace_dynstr(d_val, name)
                if d_tag == 1:
                    needed.append(name)

        f.seek(0)
        f.write(data)
        f.truncate()
        os.chmod(path, 0o755)
        return needed


def process_abi(out_dir, abi, licenses_dir):
    arch = ABI_TO_ARCH.get(abi)
    if not arch:
        raise RuntimeError(f"unsupported Android ABI for clang: {abi}")

    cache_dir = os.path.join(out_dir, "clang-cache", arch)
    os.makedirs(cache_dir, exist_ok=True)
    pkg_index = os.path.join(cache_dir, "Packages")
    if not os.path.exists(pkg_index):
        download(f"{TERMUX_BASE}dists/stable/main/binary-{arch}/Packages", pkg_index)
    pkgs = parse_packages(pkg_index)

    debs = {}
    for name in PACKAGES:
        p = pkgs[name]
        fn = p["Filename"]
        deb_path = os.path.join(cache_dir, os.path.basename(fn))
        if not os.path.exists(deb_path):
            print(f"android-clang: fetching {os.path.basename(fn)}", flush=True)
            download(TERMUX_BASE + fn, deb_path)
        debs[name] = (p["Version"], TERMUX_BASE + fn, deb_path)

    jni_dir = os.path.join(out_dir, "jniLibs", abi)
    stamp = os.path.join(cache_dir, f".stamp-{abi}")
    stamp_text = "\n".join(f"{n}={debs[n][0]}" for n in PACKAGES) + "\n"
    lic_sources = os.path.join(licenses_dir, f"sources-{abi}.txt") if licenses_dir else ""
    if os.path.exists(stamp) and os.path.isdir(jni_dir) and (not lic_sources or os.path.exists(lic_sources)):
        with open(stamp, encoding="utf-8") as f:
            if f.read() == stamp_text:
                return

    shutil.rmtree(jni_dir, ignore_errors=True)
    os.makedirs(jni_dir, exist_ok=True)

    prefix = "data/data/com.termux/files/usr"
    needed_map = {}
    doc_links = {}

    for pkg_name in PACKAGES:
        _, _, deb_path = debs[pkg_name]
        raw_tar, mode = read_deb_tar(deb_path)
        with tarfile.open(fileobj=io.BytesIO(raw_tar), mode=mode) as tf:
            members = {m.name.lstrip("./"): m for m in tf.getmembers()}

            if pkg_name == "clang":
                clang_bins = [
                    k for k, m in members.items()
                    if re.fullmatch(rf"{prefix}/bin/clang-[0-9]+", k) and m.isfile()
                ]
                if len(clang_bins) != 1:
                    raise RuntimeError(f"{abi}: expected one clang-N binary, got {clang_bins}")
                out_path = os.path.join(jni_dir, "libclang.so")
                with open(out_path, "wb") as out_f:
                    shutil.copyfileobj(tf.extractfile(members[clang_bins[0]]), out_f)
                needed_map["libclang.so"] = patch_elf(out_path)

            if pkg_name == "lld":
                m = resolve_tar_member(members, f"{prefix}/bin/lld")
                out_path = os.path.join(jni_dir, "liblld.so")
                with open(out_path, "wb") as out_f:
                    shutil.copyfileobj(tf.extractfile(m), out_f)
                needed_map["liblld.so"] = patch_elf(out_path)

            for lib in LIBS_WANTED:
                tar_key = f"{prefix}/lib/{lib}"
                if tar_key in members and not os.path.exists(os.path.join(jni_dir, lib)):
                    m = resolve_tar_member(members, tar_key)
                    out_path = os.path.join(jni_dir, lib)
                    with open(out_path, "wb") as out_f:
                        shutil.copyfileobj(tf.extractfile(m), out_f)
                    needed_map[lib] = patch_elf(out_path)

            if licenses_dir:
                for k, m in members.items():
                    if re.match(rf"{prefix}/share/doc/[^/]+/(copyright|LICENSE.*|COPYING.*)", k):
                        if m.isfile():
                            rel = k[len(f"{prefix}/share/doc/"):]
                            dest = os.path.join(licenses_dir, rel)
                            os.makedirs(os.path.dirname(dest), exist_ok=True)
                            with open(dest, "wb") as out_f:
                                shutil.copyfileobj(tf.extractfile(m), out_f)
                        elif m.issym():
                            doc_links.setdefault(pkg_name, []).append(os.path.basename(m.linkname))

    # Verify every library dependency resolves inside SYSTEM_LIBS or jni_dir.
    present = set(needed_map.keys())
    for lib, deps in needed_map.items():
        missing = [d for d in deps if d not in SYSTEM_LIBS and d not in present]
        if missing:
            raise RuntimeError(f"{abi} {lib}: missing dependencies {missing}")

    if licenses_dir:
        os.makedirs(licenses_dir, exist_ok=True)
        with open(lic_sources, "w", encoding="utf-8") as f:
            f.write("Termux toolchain packages\n\n")
            for name in sorted(debs):
                ver, url, _ = debs[name]
                note = f" ({', '.join(doc_links[name])})" if name in doc_links else ""
                f.write(f"{name} {ver}{note}\n  {url}\n")

    with open(stamp, "w", encoding="utf-8") as f:
        f.write(stamp_text)
    print(f"android-clang: prepared {abi} in {jni_dir}", flush=True)


def main():
    if len(sys.argv) < 3:
        print("usage: android-clang.py OUT_DIR ABIS [LICENSES_DIR]", file=sys.stderr)
        sys.exit(1)
    out_dir = sys.argv[1]
    abis = [a.strip() for a in sys.argv[2].split(",") if a.strip()]
    licenses_dir = sys.argv[3] if len(sys.argv) > 3 else ""
    for abi in abis:
        process_abi(out_dir, abi, licenses_dir)


if __name__ == "__main__":
    main()
