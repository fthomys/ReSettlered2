/* The report on an S2.EXE that no config knows (docs/launcher.md, "Unknown
 * S2.EXE"). The player pastes it into an issue instead of sending the file,
 * which they may not share. It holds sizes, header fields and a short hash
 * of each page, so comparing it with the known builds shows whether the
 * code is the same and only the file around it differs, or whether it is
 * another build. No page, string or path of the file is in it. */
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

/* the pages of one object, in file order, as short hashes */
static void add_pages(Buf *b, const uint8_t *raw, size_t size, uint32_t first, uint32_t count,
                      uint32_t page_table, uint32_t data_pages, uint32_t page_size,
                      uint32_t last_size, uint32_t num_pages)
{
    if (count > MAX_PAGES) {
        buf_addf(b, "    %u pages, too many to list\n", count);
        return;
    }
    for (uint32_t k = 0; k < count; k++) {
        if (k % HASHES_PER_LINE == 0)
            buf_addf(b, "%s    %4u:", k ? "\n" : "", first + k);
        uint64_t entry = (uint64_t)page_table + (uint64_t)(first + k - 1) * 4;
        if (entry + 4 > size) {
            buf_add(b, " outside");
            break;
        }
        const uint8_t *e = raw + entry;
        uint32_t no = (uint32_t)e[0] << 16 | (uint32_t)e[1] << 8 | e[2];
        if (e[3] != 0 || no == 0) {
            buf_add(b, " zero----");      /* a zero-filled or invalid page: no bytes in the file */
            continue;
        }
        uint64_t off = data_pages + (uint64_t)(no - 1) * page_size;
        uint32_t len = no == num_pages ? last_size : page_size;
        if (off >= size) {
            buf_add(b, " outside");
            continue;
        }
        if (off + len > size)
            len = (uint32_t)(size - off);
        buf_add(b, " ");
        add_hash(b, raw + off, len);
    }
    buf_add(b, "\n");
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
    uint32_t num_pages = rd32(p + 0x14), page_size = rd32(p + 0x28), last_size = rd32(p + 0x2C);
    uint32_t num_objs = rd32(p + 0x44);
    uint32_t obj_table = h + rd32(p + 0x40), page_table = h + rd32(p + 0x48);
    uint32_t data_pages = rd32(p + 0x80);
    buf_addf(&b, "pages: %u of %u bytes, the last %u\n", num_pages, page_size, last_size);
    buf_addf(&b, "entry: object %u + %#x, stack: object %u + %#x, stack size %#x\n", rd32(p + 0x18),
             rd32(p + 0x1C), rd32(p + 0x20), rd32(p + 0x24), rd32(p + 0xAC));
    buf_addf(&b, "tables: fixups %u bytes, loader section %u bytes, imports %u, data at %#x\n",
             rd32(p + 0x30), rd32(p + 0x38), rd32(p + 0x74), data_pages);
    uint64_t end = (uint64_t)data_pages + (num_pages ? (uint64_t)(num_pages - 1) * page_size + last_size : 0);
    buf_addf(&b, "after the last page: %lld bytes\n", (long long)size - (long long)end);
    if (data_pages > h && data_pages <= size) {
        sha256_hex(raw + h, data_pages - h, stub);
        buf_addf(&b, "loader section: %u bytes from the header, sha256 %.16s\n", data_pages - h, stub);
    }

    if (!page_size || page_size > 0x10000 || num_objs > 64 ||
        (uint64_t)obj_table + (uint64_t)num_objs * 24 > size) {
        buf_add(&b, "objects: unreadable\n");
        return b.s;
    }
    buf_addf(&b, "objects: %u\n", num_objs);
    for (uint32_t i = 0; i < num_objs; i++) {
        const uint8_t *e = raw + obj_table + i * 24;
        uint32_t first = rd32(e + 12), count = rd32(e + 16);
        buf_addf(&b, "  %u: size %#x, base %#x, flags %#x, pages %u to %u\n", i + 1, rd32(e),
                 rd32(e + 4), rd32(e + 8), first, first + count - 1);
        if (!first || count > num_pages)
            continue;
        add_pages(&b, raw, size, first, count, page_table, data_pages, page_size, last_size,
                  num_pages);
    }
    return b.s;
}
