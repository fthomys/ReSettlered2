/* DOS/4GW Linear Executable loader, the same as tools/le.py (which
 * tools/addrmap.py uses and which must relocate alike): the objects at their
 * base addresses with every internal fixup applied, plus the list of
 * fixups, which tells the analysis where code and data pointers live. */
#include <stdlib.h>
#include <string.h>

#include "recomp.h"

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static void wr32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v, p[1] = (uint8_t)(v >> 8), p[2] = (uint8_t)(v >> 16), p[3] = (uint8_t)(v >> 24);
}

LEObject *le_object_at(LEFile *le, uint32_t addr)
{
    for (int i = 0; i < le->nobj; i++) {
        LEObject *o = &le->objects[i];
        uint64_t end = (uint64_t)o->base + (o->vsize ? o->vsize : 1);
        if (o->base <= addr && addr < end)
            return o;
    }
    return NULL;
}

static void apply_one(LEFile *le, const Fixup *fx)
{
    LEObject *obj = le_object_at(le, fx->src);
    if (!obj)
        return;
    uint32_t off = fx->src - obj->base;
    switch (fx->kind) {
    case 7:     /* 32-bit offset */
    case 6:     /* 16:32 pointer */
        if ((uint64_t)off + 4 <= obj->vsize)
            wr32(obj->data + off, fx->target);
        break;
    case 8:     /* 32-bit self-relative */
        if ((uint64_t)off + 4 <= obj->vsize)
            wr32(obj->data + off, fx->target - (fx->src + 4));
        break;
    case 5:     /* 16-bit offset */
        if ((uint64_t)off + 2 <= obj->vsize) {
            obj->data[off] = (uint8_t)fx->target;
            obj->data[off + 1] = (uint8_t)(fx->target >> 8);
        }
        break;
    default:    /* 2: 16-bit selector, the runtime's flat selector */
        break;
    }
}

static void need(const LEFile *le, size_t off, size_t n)
{
    if (off + n > le->raw_size)
        rc_fatal("S2.EXE is truncated (LE structure at %#zx)", off);
}

void le_load(LEFile *le, const uint8_t *raw, size_t size, uint32_t delta)
{
    memset(le, 0, sizeof *le);
    le->raw = raw;
    le->raw_size = size;
    need(le, 0x3C, 4);
    uint32_t h = rd32(raw + 0x3C);
    need(le, h, 0xB0);
    if (raw[h] != 'L' || raw[h + 1] != 'E')
        rc_fatal("not an LE executable");
    le->num_pages = rd32(raw + h + 0x14);
    le->eip_obj = rd32(raw + h + 0x18);
    le->eip_off = rd32(raw + h + 0x1C);
    le->esp_obj = rd32(raw + h + 0x20);
    le->esp_off = rd32(raw + h + 0x24);
    le->page_size = rd32(raw + h + 0x28);
    le->last_page_size = rd32(raw + h + 0x2C);
    uint32_t obj_table = h + rd32(raw + h + 0x40);
    uint32_t num_objs = rd32(raw + h + 0x44);
    uint32_t page_table = h + rd32(raw + h + 0x48);
    uint32_t fixup_page_table = h + rd32(raw + h + 0x68);
    uint32_t fixup_record_table = h + rd32(raw + h + 0x6C);
    uint32_t data_pages = rd32(raw + h + 0x80);

    need(le, obj_table, (size_t)num_objs * 24);
    le->objects = xcalloc(num_objs + 8, sizeof *le->objects);
    le->nobj = (int)num_objs;
    for (uint32_t i = 0; i < num_objs; i++) {
        const uint8_t *e = raw + obj_table + i * 24;
        LEObject *o = &le->objects[i];
        o->index = (int)i + 1;
        o->vsize = rd32(e);
        o->base = rd32(e + 4) + delta;
        o->flags = rd32(e + 8);
        o->page_index = rd32(e + 12);
        o->page_count = rd32(e + 16);
    }

    /* pages: logical page (1-based) -> owning object and offset in it */
    LEObject **owner = xcalloc(le->num_pages + 2, sizeof *owner);
    uint32_t *owner_off = xcalloc(le->num_pages + 2, sizeof *owner_off);
    for (int i = 0; i < le->nobj; i++) {
        LEObject *o = &le->objects[i];
        o->data = xcalloc(o->vsize ? o->vsize : 1, 1);
        for (uint32_t k = 0; k < o->page_count; k++) {
            uint32_t logical = o->page_index + k;
            need(le, page_table + (size_t)(logical - 1) * 4, 4);
            const uint8_t *e = raw + page_table + (logical - 1) * 4;
            uint32_t page_no = (uint32_t)e[0] << 16 | (uint32_t)e[1] << 8 | e[2];
            uint8_t flags = e[3];
            if (logical <= le->num_pages + 1) {
                owner[logical] = o;
                owner_off[logical] = k * le->page_size;
            }
            if (flags != 0 || page_no == 0)
                continue;       /* zero-filled or invalid page */
            uint32_t psize = page_no == le->num_pages ? le->last_page_size : le->page_size;
            uint64_t off = data_pages + (uint64_t)(page_no - 1) * le->page_size;
            uint64_t dst = (uint64_t)k * le->page_size;
            uint64_t avail = off < size ? size - off : 0;
            uint64_t chunk = psize < avail ? psize : avail;
            if (dst < o->vsize) {
                uint64_t n = chunk < o->vsize - dst ? chunk : o->vsize - dst;
                memcpy(o->data + dst, raw + off, (size_t)n);
            }
        }
    }

    size_t capfix = 1024;
    le->fixups = xmalloc(capfix * sizeof *le->fixups);
    for (uint32_t logical = 1; logical <= le->num_pages; logical++) {
        need(le, fixup_page_table + (size_t)logical * 4, 4);
        uint32_t start = rd32(raw + fixup_page_table + (logical - 1) * 4);
        uint32_t end = rd32(raw + fixup_page_table + logical * 4);
        if (!owner[logical])
            continue;
        LEObject *obj = owner[logical];
        uint32_t page_off = owner_off[logical];
        size_t p = fixup_record_table + start, pend = fixup_record_table + end;
        need(le, pend, 0);
        while (p < pend) {
            uint8_t src_type = raw[p], flags = raw[p + 1];
            p += 2;
            int count = 1;
            int16_t srcoff = 0;
            if (src_type & 0x20) {
                count = raw[p++];
            } else {
                srcoff = (int16_t)rd16(raw + p);
                p += 2;
            }
            if (flags & 3)
                rc_fatal("fixup target type %d (imports) at page %u", flags & 3, logical);
            uint32_t tobj;
            if (flags & 0x40) {
                tobj = rd16(raw + p);
                p += 2;
            } else {
                tobj = raw[p++];
            }
            int kind = src_type & 0x0F;
            uint32_t toff = 0;
            if (kind != 2) {    /* 16-bit selector fixups have no offset */
                if (flags & 0x10) {
                    toff = rd32(raw + p);
                    p += 4;
                } else {
                    toff = rd16(raw + p);
                    p += 2;
                }
            }
            if (tobj < 1 || tobj > (uint32_t)le->nobj)
                rc_fatal("fixup to object %u", tobj);
            for (int c = 0; c < count; c++) {
                int16_t so = srcoff;
                if (src_type & 0x20) {
                    so = (int16_t)rd16(raw + p);
                    p += 2;
                }
                if (le->nfix == capfix) {
                    capfix *= 2;
                    le->fixups = xrealloc(le->fixups, capfix * sizeof *le->fixups);
                }
                Fixup *f = &le->fixups[le->nfix++];
                f->src = obj->base + page_off + (uint32_t)(int32_t)so;
                f->kind = kind;
                f->target = le->objects[tobj - 1].base + toff;
            }
        }
    }
    free(owner);
    free(owner_off);
    for (size_t i = 0; i < le->nfix; i++)
        apply_one(le, &le->fixups[i]);
}

size_t le_read(LEFile *le, uint32_t addr, uint8_t *out, size_t n)
{
    LEObject *o = le_object_at(le, addr);
    if (!o)
        rc_fatal("read outside the image at %#x", addr);
    uint32_t off = addr - o->base;
    size_t avail = off < o->vsize ? o->vsize - off : 0;
    if (n > avail)
        n = avail;
    memcpy(out, o->data + off, n);
    return n;
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

/* Move [lo, hi) to a new object at new_base with room to grow (le.py's
 * relocate_range): same alignment modulo 64, scale times the size, cut at
 * every referenced address with split; all fixups into the range follow. */
LEObject *le_relocate_range(LEFile *le, uint32_t lo, uint32_t hi, uint32_t scale,
                            uint32_t new_base, bool split, int *pieces, int *moved)
{
    U32Vec cuts = {0};
    vec_push(&cuts, lo);
    if (split)
        for (size_t i = 0; i < le->nfix; i++)
            if (lo <= le->fixups[i].target && le->fixups[i].target < hi && !vec_has(&cuts, le->fixups[i].target))
                vec_push(&cuts, le->fixups[i].target);
    qsort(cuts.v, cuts.n, sizeof *cuts.v, cmp_u32);
    size_t np = cuts.n;
    uint32_t (*map)[3] = xmalloc(np * sizeof *map);
    uint8_t *data = NULL;
    size_t len = 0;
    int64_t cur = new_base;
    for (size_t i = 0; i < np; i++) {
        uint32_t a = cuts.v[i], b = i + 1 < np ? cuts.v[i + 1] : hi;
        cur += (((int64_t)a - cur) % 64 + 64) % 64;
        size_t size = (size_t)(b - a) * scale;
        map[i][0] = a, map[i][1] = b, map[i][2] = (uint32_t)cur;
        size_t pad = (size_t)(cur - new_base) - len;
        data = xrealloc(data, len + pad + size);
        memset(data + len, 0, pad + size);
        len += pad;
        /* as le.py: a read cut short by the object's end shortens the copy */
        size_t got = le_read(le, a, data + len, b - a);
        len += got + (size - (b - a));
        cur += (int64_t)size;
    }
    le->objects = xrealloc(le->objects, (size_t)(le->nobj + 1) * sizeof *le->objects);
    LEObject *obj = &le->objects[le->nobj];
    memset(obj, 0, sizeof *obj);
    obj->index = le->nobj + 1;
    obj->vsize = (uint32_t)len;
    obj->base = new_base;
    obj->flags = 0x2043;
    obj->data = data;
    le->nobj++;
    int m = 0;
    for (size_t i = 0; i < le->nfix; i++) {
        Fixup *fx = &le->fixups[i];
        for (size_t k = 0; k < np; k++)
            if (map[k][0] <= fx->target && fx->target < map[k][1]) {
                fx->target = map[k][2] + (fx->target - map[k][0]);
                apply_one(le, fx);
                m++;
                break;
            }
    }
    free(map);
    free(cuts.v);
    *pieces = (int)np;
    *moved = m;
    return obj;
}

uint32_t le_entry(const LEFile *le)
{
    return le->objects[le->eip_obj - 1].base + le->eip_off;
}

uint32_t le_initial_esp(const LEFile *le)
{
    return le->objects[le->esp_obj - 1].base + le->esp_off;
}
