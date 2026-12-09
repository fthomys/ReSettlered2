/* DPMI host replacement (int 31h): selectors, memory, interrupt vectors. */
#include <stdlib.h>
#include <string.h>

#include "rt.h"

#define MAX_DESC 1024

typedef struct {
    uint32_t base, limit;
    uint16_t access;
    bool used;
} Desc;

static Desc ldt[MAX_DESC];

typedef struct {
    uint16_t sel;
    uint32_t off;
    bool hooked;
} PmVector;

static PmVector pmvec[256];
static uint32_t rmvec[256];       /* seg:off as written by the game */

uint32_t sel_base(uint16_t sel)
{
    unsigned i = sel >> 3;
    if (i >= MAX_DESC || !ldt[i].used)
        return 0;
    return ldt[i].base;
}

/* n free descriptors in a row, the first one's selector, or 0 */
static uint16_t sel_run(unsigned n, uint32_t base, uint32_t limit, uint16_t access)
{
    for (unsigned i = 9; n && i + n <= MAX_DESC; i++) {
        unsigned k = 0;
        while (k < n && !ldt[i + k].used)
            k++;
        if (k < n) {
            i += k;
            continue;
        }
        for (k = 0; k < n; k++)
            ldt[i + k] = (Desc){base, limit, access, true};
        return (uint16_t)(i << 3);
    }
    return 0;
}

static uint16_t sel_new(uint32_t base, uint32_t limit, uint16_t access)
{
    uint16_t s = sel_run(1, base, limit, access);
    if (!s)
        fatal("out of selectors");
    return s;
}

uint16_t sel_alloc(uint32_t base, uint32_t limit)
{
    return sel_new(base, limit, 0x92);
}

void rt_load_seg(int seg, uint16_t sel)
{
    unsigned i = sel >> 3;
    cpu.sreg[seg] = sel;
    if (sel < 4) {               /* null selector */
        cpu.sbase[seg] = 0;
        return;
    }
    if (i >= MAX_DESC || !ldt[i].used) {
        WARN("load of invalid selector %#x into segment %d", sel, seg);
        cpu.sbase[seg] = 0;
        return;
    }
    cpu.sbase[seg] = ldt[i].base;
    if ((seg == SEG_SS || seg == SEG_CS) && ldt[i].base)
        WARN("segment %d loaded with selector %#x, base %#x: not supported", seg, sel, ldt[i].base);
}

void dpmi_init(void)
{
    ldt[SEL_CODE >> 3] = (Desc){0, 0xFFFFFFFF, 0x9A, true};
    ldt[SEL_DATA >> 3] = (Desc){0, 0xFFFFFFFF, 0x92, true};
    ldt[SEL_PSP >> 3] = (Desc){PSP_BASE, 0xFF, 0x92, true};
    ldt[SEL_ENV >> 3] = (Desc){ENV_BASE, 0x7FF, 0x92, true};
    /* DOS/4GW maps selector 0040h onto the BIOS data area */
    ldt[0x40 >> 3] = (Desc){BDA_BASE, 0xFF, 0x92, true};
    for (int n = 0; n < 256; n++) {
        pmvec[n].sel = SEL_CODE;
        pmvec[n].off = MAGIC_ISR(n);
        pmvec[n].hooked = false;
    }
}

uint32_t pm_vector_get(int n, uint16_t *sel)
{
    if (sel)
        *sel = pmvec[n].sel;
    return pmvec[n].off;
}

uint32_t rm_vector_get(int n)
{
    return rmvec[n & 0xFF];
}

bool pm_vector_hooked(int n)
{
    return pmvec[n].hooked;
}

void pm_vector_set(int n, uint16_t sel, uint32_t off)
{
    pmvec[n].sel = sel;
    pmvec[n].off = off;
    pmvec[n].hooked = !(off >= MAGIC_BASE && off < MAGIC_END);
    DEBUG("int %#x vector -> %04x:%08x", n, sel, off);
}

/* DOS memory: first-fit list inside the low megabyte. */
typedef struct {
    uint32_t start, paras;
    uint16_t sel;
    bool used;
} DosBlock;
static DosBlock dosblk[64];

/* The block's address, its real-mode segment and the selector that
 * covers it; 0 when there is no room. */
uint32_t dosmem_alloc(uint32_t paras, uint16_t *seg, uint16_t *sel)
{
    uint32_t at = DOSMEM_START;
    for (;;) {
        bool clash = false;
        for (int i = 0; i < 64; i++) {
            DosBlock *b = &dosblk[i];
            if (b->used && at < b->start + b->paras * 16 && b->start < at + paras * 16) {
                at = (b->start + b->paras * 16 + 15) & ~15u;
                clash = true;
            }
        }
        if (!clash)
            break;
    }
    if (at + paras * 16 > DOSMEM_END)
        return 0;
    for (int i = 0; i < 64; i++) {
        if (!dosblk[i].used) {
            dosblk[i] = (DosBlock){at, paras, sel_alloc(at, paras ? paras * 16 - 1 : 0), true};
            if (seg)
                *seg = (uint16_t)(at >> 4);
            if (sel)
                *sel = dosblk[i].sel;
            memset(MEM + at, 0, paras * 16);
            return at;
        }
    }
    return 0;
}

int dosmem_find(uint16_t id, bool rm)
{
    for (int i = 0; i < 64; i++)
        if (dosblk[i].used && (rm ? dosblk[i].start == (uint32_t)id << 4 : dosblk[i].sel == id))
            return i;
    return -1;
}

void dosmem_free(int block)
{
    dosblk[block].used = false;
    ldt[dosblk[block].sel >> 3].used = false;
}

/* Grows or shrinks the block in place, up to the next block; when it does
 * not fit, *most is the size it could have. The selector's limit
 * follows. */
bool dosmem_resize(int block, uint32_t paras, uint32_t *most)
{
    DosBlock *b = &dosblk[block];
    uint32_t end = DOSMEM_END;
    for (int i = 0; i < 64; i++)
        if (i != block && dosblk[i].used && dosblk[i].start > b->start && dosblk[i].start < end)
            end = dosblk[i].start;
    if (paras > (end - b->start) / 16) {
        *most = (end - b->start) / 16;
        return false;
    }
    b->paras = paras;
    ldt[b->sel >> 3].limit = paras ? paras * 16 - 1 : 0;
    return true;
}

uint32_t dosmem_largest(void)
{
    uint32_t best = 0;
    for (uint32_t at = DOSMEM_START; at < DOSMEM_END; at += 16) {
        uint32_t end = DOSMEM_END;
        bool inside = false;
        for (int i = 0; i < 64; i++) {
            DosBlock *b = &dosblk[i];
            if (!b->used)
                continue;
            if (at >= b->start && at < b->start + b->paras * 16) {
                inside = true;
                at = b->start + b->paras * 16 - 16;
                break;
            }
            if (b->start > at && b->start < end)
                end = b->start;
        }
        if (!inside && (end - at) / 16 > best)
            best = (end - at) / 16;
        if (!inside)
            at = end - 16;
    }
    return best;
}

/* Extended memory: bump allocator with exact-size reuse of freed blocks.
 * Handles are the block addresses. */
typedef struct {
    uint32_t addr, size;
    bool used;
} MemBlock;
static MemBlock memblk[4096];
static int nmemblk;
static uint32_t heap_top = HEAP_START;

static uint32_t xmem_alloc(uint32_t size)
{
    /* rounding up past 4 GiB would make it 0, which any free block fits */
    if (size > HEAP_END - HEAP_START)
        return 0;
    size = (size + 0xFFF) & ~0xFFFu;
    for (int i = 0; i < nmemblk; i++) {
        if (!memblk[i].used && memblk[i].size >= size) {
            memblk[i].used = true;
            memset(MEM + memblk[i].addr, 0, memblk[i].size);
            return memblk[i].addr;
        }
    }
    if (size > HEAP_END - heap_top || nmemblk == 4096)
        return 0;
    uint32_t a = heap_top;
    heap_top += size;
    /* a guard page between blocks, where there is room for one */
    heap_top += HEAP_END - heap_top < 0x1000 ? HEAP_END - heap_top : 0x1000;
    mem_commit(a, size);
    memblk[nmemblk++] = (MemBlock){a, size, true};
    return a;
}

static MemBlock *xmem_find(uint32_t addr)
{
    for (int i = 0; i < nmemblk; i++)
        if (memblk[i].used && memblk[i].addr == addr)
            return &memblk[i];
    return NULL;
}

static uint32_t xmem_free_bytes(void)
{
    return HEAP_END - heap_top;
}

bool dpmi_in_heap(uint32_t addr, uint32_t size)
{
    for (int i = 0; i < nmemblk; i++) {
        if (memblk[i].used && addr >= memblk[i].addr &&
            size <= memblk[i].size && addr - memblk[i].addr <= memblk[i].size - size)
            return true;
    }
    return false;
}

/* Real-mode register structure used by DPMI 0300h-0302h */
enum { RM_EDI = 0, RM_ESI = 4, RM_EBP = 8, RM_EBX = 16, RM_EDX = 20, RM_ECX = 24, RM_EAX = 28,
       RM_FLAGS = 32, RM_ES = 34, RM_DS = 36, RM_FS = 38, RM_GS = 40, RM_IP = 42, RM_CS = 44,
       RM_SP = 46, RM_SS = 48 };

void hle_service(int n, Regs *r);

void dpmi_call_rm_int(int n, uint32_t s)
{
    Regs r = {0};
    r.edi = RD(s + RM_EDI); r.esi = RD(s + RM_ESI); r.ebp = RD(s + RM_EBP);
    r.ebx = RD(s + RM_EBX); r.edx = RD(s + RM_EDX); r.ecx = RD(s + RM_ECX); r.eax = RD(s + RM_EAX);
    r.es = RW(s + RM_ES); r.ds = RW(s + RM_DS); r.fs = RW(s + RM_FS); r.gs = RW(s + RM_GS);
    uint16_t fl = RW(s + RM_FLAGS);
    r.cf = fl & 1;
    r.zf = (fl >> 6) & 1;
    r.rm = true;
    hle_service(n, &r);
    WD(s + RM_EDI, r.edi); WD(s + RM_ESI, r.esi); WD(s + RM_EBP, r.ebp);
    WD(s + RM_EBX, r.ebx); WD(s + RM_EDX, r.edx); WD(s + RM_ECX, r.ecx); WD(s + RM_EAX, r.eax);
    WW(s + RM_ES, r.es); WW(s + RM_DS, r.ds);
    fl = (fl & ~0x41) | (r.cf & 1) | ((r.zf & 1) << 6);
    WW(s + RM_FLAGS, fl);
}

static void ok(void) { cpu.cf = 0; }
static void fail(uint16_t code) { cpu.cf = 1; AX = code; }

void dpmi_int31(void)
{
    uint16_t fn = AX;
    TRACE("dpmi %04x bx=%04x cx=%04x dx=%04x", fn, BX, CX, DX);
    switch (fn) {
    case 0x0000: {           /* allocate LDT descriptors, CX of them in a row */
        uint16_t first = sel_run(CX, 0, 0, 0x92);
        if (!first) {
            fail(CX ? 0x8011 : 0x8021);
            break;
        }
        AX = first;
        ok();
        break;
    }
    case 0x0001:             /* free descriptor */
        if ((BX >> 3) >= 5 && (BX >> 3) < MAX_DESC)
            ldt[BX >> 3].used = false;
        ok();
        break;
    case 0x0002: {           /* segment to descriptor */
        uint32_t base = (uint32_t)BX << 4;
        for (unsigned i = 5; i < MAX_DESC; i++) {
            if (ldt[i].used && ldt[i].base == base && ldt[i].limit == 0xFFFF && ldt[i].access == 0x93) {
                AX = (uint16_t)(i << 3);
                ok();
                return;
            }
        }
        AX = sel_new(base, 0xFFFF, 0x93);
        ok();
        break;
    }
    case 0x0003:
        AX = 8;
        ok();
        break;
    case 0x0006: {           /* get segment base */
        uint32_t b = sel_base(BX);
        CX = b >> 16;
        DX = b & 0xFFFF;
        ok();
        break;
    }
    case 0x0007:             /* set segment base */
        if ((BX >> 3) < MAX_DESC) {
            ldt[BX >> 3].base = ((uint32_t)CX << 16) | DX;
            for (int s = 0; s < 6; s++)
                if (cpu.sreg[s] == BX)
                    cpu.sbase[s] = ldt[BX >> 3].base;
        }
        ok();
        break;
    case 0x0008:             /* set limit */
        if ((BX >> 3) < MAX_DESC)
            ldt[BX >> 3].limit = ((uint32_t)CX << 16) | DX;
        ok();
        break;
    case 0x0009:             /* set access rights */
        if ((BX >> 3) < MAX_DESC)
            ldt[BX >> 3].access = CX;
        ok();
        break;
    case 0x000A: {           /* create alias */
        unsigned i = BX >> 3;
        if (i >= MAX_DESC || !ldt[i].used) {
            fail(0x8022);
            break;
        }
        AX = sel_new(ldt[i].base, ldt[i].limit, 0x92);
        ok();
        break;
    }
    case 0x000B: {           /* get descriptor */
        unsigned i = BX >> 3;
        uint32_t p = EDI + cpu.sbase[SEG_ES];
        Desc *d = i < MAX_DESC ? &ldt[i] : &ldt[0];
        uint32_t lim = d->limit > 0xFFFFF ? d->limit >> 12 : d->limit;
        uint8_t gran = (d->limit > 0xFFFFF ? 0x80 : 0) | 0x40 | ((lim >> 16) & 0xF);
        WW(p, lim & 0xFFFF);
        WW(p + 2, d->base & 0xFFFF);
        WB(p + 4, (d->base >> 16) & 0xFF);
        WB(p + 5, d->access | 0x60);
        WB(p + 6, gran);
        WB(p + 7, d->base >> 24);
        ok();
        break;
    }
    case 0x000C: {           /* set descriptor */
        unsigned i = BX >> 3;
        uint32_t p = EDI + cpu.sbase[SEG_ES];
        if (i < MAX_DESC) {
            uint32_t lim = RW(p) | ((RB(p + 6) & 0xF) << 16);
            if (RB(p + 6) & 0x80)
                lim = (lim << 12) | 0xFFF;
            ldt[i].base = RW(p + 2) | (RB(p + 4) << 16) | ((uint32_t)RB(p + 7) << 24);
            ldt[i].limit = lim;
            ldt[i].access = RB(p + 5);
            ldt[i].used = true;
        }
        ok();
        break;
    }
    case 0x0100: {           /* allocate DOS memory */
        uint16_t seg, sel;
        if (!dosmem_alloc(BX, &seg, &sel)) {
            BX = (uint16_t)dosmem_largest();
            fail(0x0008);
            break;
        }
        AX = seg;
        DX = sel;
        ok();
        break;
    }
    case 0x0101: {           /* free DOS memory */
        int b = dosmem_find(DX, false);
        if (b >= 0)
            dosmem_free(b);
        ok();
        break;
    }
    case 0x0102: {           /* resize DOS memory */
        int b = dosmem_find(DX, false);
        uint32_t most;
        if (b < 0) {
            fail(0x8022);
        } else if (!dosmem_resize(b, BX, &most)) {
            BX = (uint16_t)most;
            fail(0x0008);
        } else {
            ok();
        }
        break;
    }
    case 0x0200: {           /* get real-mode vector */
        uint32_t v = rmvec[BL];
        CX = v >> 16;
        DX = v & 0xFFFF;
        ok();
        break;
    }
    case 0x0201:             /* set real-mode vector */
        rmvec[BL] = ((uint32_t)CX << 16) | DX;
        DEBUG("real-mode int %#x vector set to %04x:%04x", BL, CX, DX);
        ok();
        break;
    case 0x0202:             /* get exception handler */
        CX = SEL_CODE;
        EDX = MAGIC_ISR(BL);
        ok();
        break;
    case 0x0203:             /* set exception handler */
        DEBUG("exception %d handler %04x:%08x (ignored)", BL, CX, EDX);
        ok();
        break;
    case 0x0204: {           /* get protected-mode vector */
        uint16_t sel;
        EDX = pm_vector_get(BL, &sel);
        CX = sel;
        ok();
        break;
    }
    case 0x0205:             /* set protected-mode vector */
        pm_vector_set(BL, CX, EDX);
        ok();
        break;
    case 0x0300:             /* simulate real-mode interrupt */
        dpmi_call_rm_int(BL, EDI + cpu.sbase[SEG_ES]);
        ok();
        break;
    case 0x0301:             /* call real-mode far procedure */
    case 0x0302: {
        uint32_t s = EDI + cpu.sbase[SEG_ES];
        WARN("DPMI %04x: real-mode call to %04x:%04x refused (no real-mode code runs here)",
             fn, RW(s + RM_CS), RW(s + RM_IP));
        fail(0x8001);
        break;
    }
    case 0x0303:             /* allocate real-mode callback */
        WARN("DPMI 0303h real-mode callback for %04x:%08x not supported", cpu.sreg[SEG_DS], ESI);
        fail(0x8015);
        break;
    case 0x0304:
        ok();
        break;
    case 0x0400:             /* version */
        AX = 0x005A;
        BX = 0x0005;
        CL = 4;
        DX = 0x0870;
        ok();
        break;
    case 0x0500: {           /* free memory information */
        uint32_t p = EDI + cpu.sbase[SEG_ES];
        uint32_t freeb = xmem_free_bytes();
        for (int k = 0; k < 0x30; k += 4)
            WD(p + k, 0xFFFFFFFF);
        WD(p + 0x00, freeb);
        WD(p + 0x04, freeb / 4096);
        WD(p + 0x08, freeb / 4096);
        WD(p + 0x0C, freeb / 4096);
        WD(p + 0x10, (HEAP_END - HEAP_START) / 4096);
        WD(p + 0x14, freeb / 4096);
        WD(p + 0x18, (HEAP_END - HEAP_START) / 4096);
        WD(p + 0x1C, freeb / 4096);
        WD(p + 0x20, 0);
        ok();
        break;
    }
    case 0x0501: {           /* allocate memory block */
        uint32_t size = ((uint32_t)BX << 16) | CX;
        uint32_t a = xmem_alloc(size);
        if (!a) {
            fail(0x8013);
            break;
        }
        BX = a >> 16; CX = a & 0xFFFF;
        SI = a >> 16; DI = a & 0xFFFF;
        DEBUG("DPMI alloc %#x bytes at %#x", size, a);
        ok();
        break;
    }
    case 0x0502: {           /* free memory block */
        MemBlock *b = xmem_find(((uint32_t)SI << 16) | DI);
        if (b)
            b->used = false;
        ok();
        break;
    }
    case 0x0503: {           /* resize memory block */
        uint32_t h = ((uint32_t)SI << 16) | DI;
        uint32_t size = ((uint32_t)BX << 16) | CX;
        MemBlock *b = xmem_find(h);
        if (!b) {
            fail(0x8023);
            break;
        }
        uint32_t a = h;
        if (size > b->size) {
            a = xmem_alloc(size);
            if (!a) {
                fail(0x8013);
                break;
            }
            memcpy(MEM + a, MEM + h, b->size);
            b->used = false;
        }
        BX = a >> 16; CX = a & 0xFFFF;
        SI = a >> 16; DI = a & 0xFFFF;
        ok();
        break;
    }
    case 0x0600: case 0x0601: case 0x0602: case 0x0603:
        ok();
        break;
    case 0x0604:
        BX = 0; CX = 4096;
        ok();
        break;
    case 0x0800: {           /* physical address mapping */
        uint32_t phys = ((uint32_t)BX << 16) | CX;
        if (phys == LFB_BASE) {
            ok();            /* the LFB is identity mapped */
        } else if (phys < LOWMEM_END) {
            ok();
        } else {
            WARN("DPMI 0800h: cannot map physical %#x", phys);
            fail(0x8021);
        }
        break;
    }
    case 0x0801:
        ok();
        break;
    case 0x0900:
        AL = cpu.ifl;
        cpu.ifl = 0;
        ok();
        break;
    case 0x0901:
        AL = cpu.ifl;
        cpu.ifl = 1;
        ok();
        break;
    case 0x0902:
        AL = cpu.ifl;
        ok();
        break;
    case 0x0A00:
        fail(0x8001);
        break;
    case 0x0E00:
        AX = 0x0045;         /* coprocessor present and enabled, 387+ */
        ok();
        break;
    case 0x0E01:
        ok();
        break;
    default:
        WARN("unhandled DPMI function %04x", fn);
        fail(0x8001);
        break;
    }
}
