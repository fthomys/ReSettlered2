#!/usr/bin/env python3
"""Compare the report on an unknown S2.EXE with known builds.

    tools/exediff.py REPORT.txt KNOWN.EXE...

The launcher's report (runtime/exereport.c, docs/launcher.md) holds header
fields and a short hash per 4 KB page of a file the player may not share.
This reads the same fields and hashes from each known build and says what
differs. A file whose header, stub and loader section match and whose pages
differ in a few places is the known build with a few bytes changed; the
pages say where. Nearly all pages differing means another build, which
tools/addrmap.py has to map.

For each differing page the output gives its address in the relocated image
and how much of the page lies under fixup records. The loader overwrites
those bytes, so a difference only there does not change the game. A report
from v1.2.10 on also holds an "image" hash per page, made without those
bytes: where it matches, the page is the same in memory and the file's
bytes under fixups are all that differ.
"""
import collections
import hashlib
import os
import re
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from le import LEFile  # noqa: E402

DELTA = 0x400000            # where the recompiler loads the image
# the bytes a fixup overwrites, as recomp/le.c applies them; a 16-bit
# selector (2) keeps its value
FIXUP_BYTES = {5: 2, 6: 4, 7: 4, 8: 4}
PAGE_HASH_CHARS = 8         # as in the report
LISTED = 8                  # differing pages named one by one


def u32(raw, off):
    return struct.unpack_from('<I', raw, off)[0]


def sha(data, chars):
    return hashlib.sha256(data).hexdigest()[:chars]


def read_exe(path, le):
    """The fields of the report, from a file and its loaded form."""
    raw = open(path, 'rb').read()
    h = u32(raw, 0x3C)
    num_pages, page_size, last_size = u32(raw, h + 0x14), u32(raw, h + 0x28), u32(raw, h + 0x2C)
    data_pages = u32(raw, h + 0x80)
    obj_table, page_table = h + u32(raw, h + 0x40), h + u32(raw, h + 0x48)
    r = {
        'size': len(raw),
        'stub': (h, sha(raw[:h], 16)),
        'pages': (num_pages, page_size, last_size),
        'entry': (u32(raw, h + 0x18), u32(raw, h + 0x1C)),
        'stack': (u32(raw, h + 0x20), u32(raw, h + 0x24), u32(raw, h + 0xAC)),
        'tables': (u32(raw, h + 0x30), u32(raw, h + 0x38), u32(raw, h + 0x74), data_pages),
        'loader': (data_pages - h, sha(raw[h:data_pages], 16)),
        'objects': [],
        'hashes': {},
        'image': {},
    }
    masks = covered_bytes(le)
    for i in range(u32(raw, h + 0x44)):
        e = obj_table + i * 24
        size, base, flags, first, count = (u32(raw, e + k) for k in (0, 4, 8, 12, 16))
        r['objects'].append((i + 1, size, base, flags, first, first + count - 1))
        for k in range(count):
            ent = page_table + (first + k - 1) * 4
            no = raw[ent] << 16 | raw[ent + 1] << 8 | raw[ent + 2]
            if raw[ent + 3] or not no:
                r['hashes'][first + k] = r['image'][first + k] = 'zero----'
                continue
            off = data_pages + (no - 1) * page_size
            n = last_size if no == num_pages else page_size
            page = raw[off:off + n]
            r['hashes'][first + k] = sha(page, PAGE_HASH_CHARS)
            cleared = bytearray(page)
            for at in masks.get(first + k, ()):
                if at < len(cleared):
                    cleared[at] = 0
            r['image'][first + k] = sha(bytes(cleared), PAGE_HASH_CHARS)
    return r


def covered_bytes(le):
    """Per page (as the page table counts them): the offsets the loader overwrites."""
    out = collections.defaultdict(set)
    for f in le.fixups:
        width = FIXUP_BYTES.get(f.kind, 0)
        o = le.object_at(f.src)
        if not o:
            continue
        for k in range(width):
            rel = f.src + k - o.base
            out[o.page_index + rel // le.page_size].add(rel % le.page_size)
    return out


def read_report(path):
    """The same fields, from the report's text."""
    r = {'objects': [], 'hashes': {}, 'image': {}}
    num = r'(0x[0-9a-f]+|\d+)'
    for line in open(path, encoding='utf-8'):
        line = line.strip()
        m = re.match(r'file: (\d+) bytes', line)
        if m:
            r['size'] = int(m.group(1))
        m = re.match(r'stub: (\d+) bytes .* sha256 (\w+)', line)
        if m:
            r['stub'] = (int(m.group(1)), m.group(2))
        m = re.match(r'pages: (\d+) of (\d+) bytes, the last (\d+)', line)
        if m:
            r['pages'] = tuple(int(x) for x in m.groups())
        m = re.match(r'entry: object %s \+ %s, stack: object %s \+ %s, stack size %s' % ((num,) * 5), line)
        if m:
            v = [int(x, 0) for x in m.groups()]
            r['entry'], r['stack'] = tuple(v[:2]), tuple(v[2:])
        m = re.match(r'tables: fixups (\d+) bytes, loader section (\d+) bytes, imports (\d+), data at %s' % num, line)
        if m:
            r['tables'] = tuple(int(x, 0) for x in m.groups())
        m = re.match(r'loader section: (\d+) bytes from the header, sha256 (\w+)', line)
        if m:
            r['loader'] = (int(m.group(1)), m.group(2))
        m = re.match(r'(\d+): size %s, base %s, flags %s, pages (\d+) to (\d+)' % ((num,) * 3), line)
        if m:
            r['objects'].append(tuple(int(x, 0) for x in m.groups()))
            continue
        # a page hash line has no "size": "first page: hash hash ..."
        m = re.match(r'(image )?\s*(\d+): ((?:[0-9a-f]{8}|zero----|outside)(?: (?:[0-9a-f]{8}|zero----|outside))*)$', line)
        if m:
            into = r['image'] if m.group(1) else r['hashes']
            for k, token in enumerate(m.group(3).split()):
                into[int(m.group(2)) + k] = token
    return r


def fixup_coverage(le, first, count):
    """Per page: records on it and bytes they cover."""
    out = {}
    for f in le.fixups:
        o = le.object_at(f.src)
        if not o:
            continue
        page = o.page_index + (f.src - o.base) // le.page_size
        if first <= page < first + count:
            recs, covered = out.get(page, (0, 0))
            out[page] = (recs + 1, covered + FIXUP_BYTES.get(f.kind, 4))
    return out


def compare(report, path):
    le = LEFile(path, DELTA)
    known = read_exe(path, le)
    print('%s' % path)
    for key in ('size', 'stub', 'pages', 'entry', 'stack', 'tables', 'loader'):
        same = report.get(key) == known[key]
        print('  %-8s %s' % (key, 'same' if same else 'differs: report %s, known %s' % (report.get(key), known[key])))
    # the object table is long; the count of objects that differ is enough
    objs = [a != b for a, b in zip(report['objects'], known['objects'])]
    same = report['objects'] == known['objects']
    print('  objects  %s' % ('same' if same else 'differ: %d of %d objects, %d in the report'
                             % (sum(objs), len(known['objects']), len(report['objects']))))
    pages = sorted(known['hashes'])
    diff = [p for p in pages if report['hashes'].get(p) != known['hashes'][p]]
    print('  hashes   %d of %d pages differ' % (len(diff), len(pages)))
    has_image = bool(report['image'])
    if has_image:
        in_memory = [p for p in pages if report['image'].get(p) != known['image'][p]]
        print('  image    %d of %d pages differ (bytes under fixups left out)' % (len(in_memory), len(pages)))
    if not diff or len(diff) > LISTED * 4:
        return
    cover = fixup_coverage(le, min(diff), max(diff) - min(diff) + 1)
    for p in diff[:LISTED]:
        obj, off = le.page_owner[p]
        lo = obj.base + off
        recs, covered = cover.get(p, (0, 0))
        verdict = ''
        if has_image:
            verdict = ', only bytes under fixups differ' if report['image'].get(p) == known['image'][p] \
                else ', the page differs in memory'
        print('    page %d: object %d, %#x-%#x, %d fixups cover %d of %d bytes%s'
              % (p, obj.index, lo, lo + le.page_size - 1, recs, covered, le.page_size, verdict))
    if len(diff) > LISTED:
        print('    and %d more' % (len(diff) - LISTED))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    report = read_report(sys.argv[1])
    for path in sys.argv[2:]:
        compare(report, path)


if __name__ == '__main__':
    main()
