/* The report on an S2.EXE that no config knows (docs/launcher.md, "Unknown
 * S2.EXE"). The player pastes it into an issue instead of sending the file,
 * which they may not share. It holds sizes, header fields and two short
 * hashes of each page, so comparing it with the known builds shows whether
 * the code is the same and only the file around it differs, or whether it
 * is another build. The second hash leaves out the bytes under fixup
 * records, which the loader overwrites: a page whose first hash differs and
 * whose second matches is the same page in memory. No page, string or path
 * of the file is in it. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../recomp/recomp.h"
#include "launcher.h"
#include "rt.h"

#define LE_FIELDS 0xB0          /* the part of the LE header the report reads */
#define PAGE_HASH_CHARS 8       /* of sha256: enough to tell pages apart */
#define HASHES_PER_LINE 12
#define MAX_PAGES 2048          /* the game has 327; a file far bigger is not this game */
#define MAX_PAGE_SIZE 0x10000

/* where the pages and their fixup records are in the file */
typedef struct {
    const uint8_t *raw;
    size_t size;
    uint32_t num_pages, page_size, last_size;
    uint32_t page_table, data_pages;
    uint32_t fixup_pages;       /* the table of each page's records, as a file offset */
    uint32_t fixup_records;
} Layout;

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void add_hash(Buf *b, const uint8_t *data, size_t n)
{
    char hex[65];
    sha256_hex(data, n, hex);
    buf_addf(b, "%.*s", PAGE_HASH_CHARS, hex);
}

/* The bytes a fixup of this kind overwrites, as recomp/le.c applies them. A
 * 16-bit selector keeps its value, so its bytes still count. */
static unsigned fixup_width(unsigned kind)
{
    switch (kind) {
    case 5:
        return 2;
    case 6:
    case 7:
    case 8:
        return 4;
    default:
        return 0;
    }
}

static void clear_at(uint8_t *page, uint32_t len, int32_t at, unsigned width)
{
    for (unsigned k = 0; k < width; k++) {
        int32_t i = at + (int32_t)k;
        if (i >= 0 && (uint32_t)i < len)
            page[i] = 0;
    }
}

/* Zeroes the bytes of one page (1-based, as the page table counts them) that
 * its fixup records cover. A record that starts on the page before has a
 * negative offset here, and the format lists it for both pages. The first
 * record that does not fit the table ends the walk: the rest of that page
 * keeps its bytes, so the hash can only differ more, never less. */
static void clear_fixups(const Layout *x, uint32_t logical, uint8_t *page, uint32_t len)
{
    uint64_t entry = (uint64_t)x->fixup_pages + (uint64_t)(logical - 1) * 4;
    if (entry + 8 > x->size)
        return;
    uint64_t p = (uint64_t)x->fixup_records + rd32(x->raw + entry);
    uint64_t end = (uint64_t)x->fixup_records + rd32(x->raw + entry + 4);
    if (p > end || end > x->size)
        return;
    while (p + 4 <= end) {
        unsigned type = x->raw[p], flags = x->raw[p + 1];
        p += 2;
        unsigned count = 1;
        int32_t single = 0;
        if (type & 0x20) {
            count = x->raw[p++];            /* several sources, one target */
        } else {
            single = (int16_t)(x->raw[p] | x->raw[p + 1] << 8);
            p += 2;
        }
        if (flags & 3)
            return;                         /* an import: another shape, not in this game */
        p += (flags & 0x40) ? 2 : 1;        /* the target object */
        if ((type & 0x0F) != 2)
            p += (flags & 0x10) ? 4 : 2;    /* the offset in it */
        unsigned width = fixup_width(type & 0x0F);
        if (type & 0x20) {
            if (p + (uint64_t)count * 2 > end)
                return;
            for (unsigned k = 0; k < count; k++, p += 2)
                clear_at(page, len, (int16_t)(x->raw[p] | x->raw[p + 1] << 8), width);
        } else {
            if (p > end)
                return;
            clear_at(page, len, single, width);
        }
    }
}

/* the pages of one object, in file order, as short hashes; with `image` the
 * hash of the page without the bytes its fixups overwrite */
static void add_pages(Buf *b, const Layout *x, uint32_t first, uint32_t count, bool image)
{
    if (count > MAX_PAGES) {
        if (!image)
            buf_addf(b, "    %u pages, too many to list\n", count);
        return;
    }
    uint8_t *scratch = image ? malloc(x->page_size) : NULL;
    if (image && !scratch)
        return;
    for (uint32_t k = 0; k < count; k++) {
        if (k % HASHES_PER_LINE == 0)
            buf_addf(b, "%s    %s%4u:", k ? "\n" : "", image ? "image " : "", first + k);
        uint64_t entry = (uint64_t)x->page_table + (uint64_t)(first + k - 1) * 4;
        if (entry + 4 > x->size) {
            buf_add(b, " outside");
            break;
        }
        const uint8_t *e = x->raw + entry;
        uint32_t no = (uint32_t)e[0] << 16 | (uint32_t)e[1] << 8 | e[2];
        if (e[3] != 0 || no == 0) {
            buf_add(b, " zero----");      /* a zero-filled or invalid page: no bytes in the file */
            continue;
        }
        uint64_t off = x->data_pages + (uint64_t)(no - 1) * x->page_size;
        uint32_t len = no == x->num_pages ? x->last_size : x->page_size;
        if (off >= x->size) {
            buf_add(b, " outside");
            continue;
        }
        if (off + len > x->size)
            len = (uint32_t)(x->size - off);
        buf_add(b, " ");
        if (image) {
            memcpy(scratch, x->raw + off, len);
            clear_fixups(x, first + k, scratch, len);
            add_hash(b, scratch, len);
        } else {
            add_hash(b, x->raw + off, len);
        }
    }
    buf_add(b, "\n");
    free(scratch);
}

char *exe_report(const uint8_t *raw, size_t size, const char *digest)
{
    Buf b = {0};
    buf_addf(&b, "ReSettlered II report on an unknown S2.EXE\n");
    buf_addf(&b, "program: %s, %s %s\n", rt_version, rt_platform, rt_arch);
    buf_addf(&b, "file: %zu bytes, sha256 %s\n", size, digest);
    buf_addf(&b, "start: %02x %02x\n", size > 0 ? raw[0] : 0, size > 1 ? raw[1] : 0);

    uint32_t h = size >= 0x40 ? rd32(raw + 0x3C) : 0;
    if (!h || (uint64_t)h + LE_FIELDS > size) {
        buf_add(&b, "header: no LE header where the DOS header points\n");
        return b.s;
    }
    char stub[65];
    sha256_hex(raw, h, stub);
    buf_addf(&b, "stub: %u bytes before the header, sha256 %.16s\n", h, stub);
    buf_addf(&b, "header: %c%c at %#x\n", raw[h] >= ' ' && raw[h] < 0x7f ? raw[h] : '?',
             raw[h + 1] >= ' ' && raw[h + 1] < 0x7f ? raw[h + 1] : '?', h);
    if (raw[h] != 'L' || raw[h + 1] != 'E')
        return b.s;

    const uint8_t *p = raw + h;
    Layout x = {
        .raw = raw,
        .size = size,
        .num_pages = rd32(p + 0x14),
        .page_size = rd32(p + 0x28),
        .last_size = rd32(p + 0x2C),
        .page_table = h + rd32(p + 0x48),
        .data_pages = rd32(p + 0x80),
        .fixup_pages = h + rd32(p + 0x68),
        .fixup_records = h + rd32(p + 0x6C),
    };
    uint32_t num_objs = rd32(p + 0x44);
    uint32_t obj_table = h + rd32(p + 0x40);
    buf_addf(&b, "pages: %u of %u bytes, the last %u\n", x.num_pages, x.page_size, x.last_size);
    buf_addf(&b, "entry: object %u + %#x, stack: object %u + %#x, stack size %#x\n", rd32(p + 0x18),
             rd32(p + 0x1C), rd32(p + 0x20), rd32(p + 0x24), rd32(p + 0xAC));
    buf_addf(&b, "tables: fixups %u bytes, loader section %u bytes, imports %u, data at %#x\n",
             rd32(p + 0x30), rd32(p + 0x38), rd32(p + 0x74), x.data_pages);
    uint64_t end = (uint64_t)x.data_pages +
                   (x.num_pages ? (uint64_t)(x.num_pages - 1) * x.page_size + x.last_size : 0);
    buf_addf(&b, "after the last page: %lld bytes\n", (long long)size - (long long)end);
    if (x.data_pages > h && x.data_pages <= size) {
        sha256_hex(raw + h, x.data_pages - h, stub);
        buf_addf(&b, "loader section: %u bytes from the header, sha256 %.16s\n", x.data_pages - h, stub);
    }

    if (!x.page_size || x.page_size > MAX_PAGE_SIZE || num_objs > 64 ||
        (uint64_t)obj_table + (uint64_t)num_objs * 24 > size) {
        buf_add(&b, "objects: unreadable\n");
        return b.s;
    }
    buf_addf(&b, "objects: %u\n", num_objs);
    buf_add(&b, "pages by object: the hash of each page, then the same with the bytes under fixup "
                "records cleared (image)\n");
    for (uint32_t i = 0; i < num_objs; i++) {
        const uint8_t *e = raw + obj_table + i * 24;
        uint32_t first = rd32(e + 12), count = rd32(e + 16);
        buf_addf(&b, "  %u: size %#x, base %#x, flags %#x, pages %u to %u\n", i + 1, rd32(e),
                 rd32(e + 4), rd32(e + 8), first, first + count - 1);
        if (!first || count > x.num_pages)
            continue;
        add_pages(&b, &x, first, count, false);
        add_pages(&b, &x, first, count, true);
    }
    return b.s;
}
