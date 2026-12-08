/* The frame around the map at any screen size.
 *
 * The game draws the border from a mask picture made for one screen size:
 * msk_6_1, msk_8_1, msk10_1 and msk12_1l + msk12_1r for 640x480, 800x600,
 * 1024x768 and 1280x1024 (the _2l/_2r ones are for split screen). It picks
 * the set by the exact screen width, so other sizes got the 640x480
 * border in the top left corner. Here the mask the game loads is fitted to
 * the real size: both halves are kept and the gap is filled with copies of
 * the border, cut where the columns (or rows) on either side of a cut
 * match best. The corner statues and the toolbar are separate pictures
 * that the game already places by the screen size.
 *
 * A mask stores run-length coded rows behind a table of 16-bit row
 * offsets, which caps it near 64 KB; the game splits its 1280x1024 frame
 * into two masks for that reason. Fitted masks are larger, so they keep
 * 32-bit row offsets for a replacement of the row lookup method. */
#include <limits.h>
#include <stdlib.h>
#include <string.h>

#include "addr.h"
#include "mod.h"

MOD("frame", NULL);

#define MASK_NAMES_END (MASK_NAMES + 13 * 10)

/* Bitmap object: +0 vtable, +4/+6 position, +8/+10 size, +12 pixel data
 * object. Pixel data object: +4 length, +9 pointer to the data. Both are
 * 24 bytes. */
#define OBJ_SIZE 24

static const int set_w[4] = {640, 800, 1024, 1280};
static const int set_h[4] = {480, 600, 768, 1024};

typedef struct {
    uint32_t name, src, obj, data;    /* mask name, game's mask, fitted one, its rows */
    uint32_t cap;                     /* allocated guest capacity of data */
    int w, h;
    uint32_t *row;              /* offset of each row from data */
} Fitted;

static Fitted fitted[16];
static int nfitted;

static void screen_size(int *w, int *h)
{
    uint32_t s = RD(SCREEN);
    *w = s ? (int16_t)RW(s + 4) : 640;
    *h = s ? (int16_t)RW(s + 6) : 480;
}

/* Pixels of a mask, -1 where transparent */
static int16_t *decode(uint32_t obj, int w, int h)
{
    uint32_t data = RD(RD(obj + 12) + 9);
    int16_t *px = malloc(sizeof *px * (size_t)w * h);
    for (int y = 0; y < h; y++) {
        uint32_t p = data + RW(data + 2 * y);
        int16_t *row = px + (size_t)y * w;
        int x = 0;
        for (;;) {
            uint8_t n = RB(p++);
            if (n == 0xFF)
                break;
            for (; n && x < w; n--)
                row[x++] = RB(p++);
            p += n;
            uint8_t t = RB(p++);
            for (; t && x < w; t--)
                row[x++] = -1;
        }
        while (x < w)
            row[x++] = -1;
    }
    return px;
}

/* How badly line mid - n continues line mid - 1, for every n: the number
 * of pixels in which line mid - n differs from line mid, which is what
 * naturally follows. Columns when vertical, rows otherwise. */
static int *cut_costs(const int16_t *px, int w, int h, bool vertical)
{
    int len = vertical ? w : h, across = vertical ? h : w;
    int mid = len / 2;
    int *cost = calloc((size_t)mid + 1, sizeof *cost);
    for (int n = 1; n <= mid; n++)
        for (int k = 0; k < across; k++) {
            int a = vertical ? px[(size_t)k * w + mid] : px[(size_t)mid * w + k];
            int b = vertical ? px[(size_t)k * w + mid - n] : px[(size_t)(mid - n) * w + k];
            cost[n] += a != b;
        }
    return cost;
}

/* Source position for each of dst positions along one axis. Both halves
 * of the source stay. A longer axis repeats stretches [mid - n, mid) of
 * the source between them, chosen by cost; a shorter one leaves out the
 * middle. The stretches keep clear of the corners, which have their own
 * outlines. */
#define CORNER 112
#define PER_CUT 8

static void plan_axis(int src, int dst, const int *cost, int *map)
{
    int mid = src / 2;
    if (dst <= src) {
        for (int i = 0; i < dst; i++)
            map[i] = i < dst / 2 ? i : i + src - dst;
        return;
    }
    int extra = dst - src;
    int lo = extra < 32 ? extra : 32, hi = mid - CORNER;
    int *best = malloc(sizeof *best * (size_t)(extra + 1));
    int *pick = malloc(sizeof *pick * (size_t)(extra + 1));
    best[0] = 0;
    for (int d = 1; d <= extra; d++) {
        best[d] = INT_MAX;
        pick[d] = 0;
        for (int n = lo; n <= hi && n <= d; n++) {
            if (best[d - n] == INT_MAX)
                continue;
            int c = best[d - n] + cost[n] + PER_CUT;
            if (c < best[d]) {
                best[d] = c;
                pick[d] = n;
            }
        }
    }
    int k = 0;
    for (int i = 0; i < mid; i++)
        map[k++] = i;
    if (best[extra] != INT_MAX) {
        for (int d = extra; d > 0; d -= pick[d])
            for (int i = mid - pick[d]; i < mid; i++)
                map[k++] = i;
    } else {
        /* only for masks too small for the corner margin */
        for (int d = extra; d > 0;) {
            int n = d < mid ? d : mid;
            for (int i = mid - n; i < mid; i++)
                map[k++] = i;
            d -= n;
        }
    }
    for (int i = mid; i < src; i++)
        map[k++] = i;
    free(best);
    free(pick);
}

typedef struct {
    uint8_t *b;
    size_t n, cap;
} Buf;

static void put(Buf *b, uint8_t v)
{
    if (b->n == b->cap) {
        b->cap = b->cap ? 2 * b->cap : 65536;
        b->b = realloc(b->b, b->cap);
    }
    b->b[b->n++] = v;
}

/* One row as the game's blitter reads it: runs of up to 254 drawn pixels
 * (count, then the pixels) alternating with runs of transparent ones
 * (count), until 0xFF where the next drawn count would be. */
static void encode_row(Buf *b, const int16_t *px, int w)
{
    int x = 0;
    while (x < w) {
        int n = 0;
        while (x + n < w && px[x + n] >= 0 && n < 254)
            n++;
        put(b, (uint8_t)n);
        for (int i = 0; i < n; i++)
            put(b, (uint8_t)px[x + i]);
        x += n;
        int t = 0;
        while (x + t < w && px[x + t] < 0 && t < 254)
            t++;
        put(b, (uint8_t)t);
        x += t;
    }
    put(b, 0xFF);
}

static uint32_t fit(uint32_t name, uint32_t obj)
{
    int sw = RW(obj + 8), sh = RW(obj + 10), sc_w, sc_h;
    screen_size(&sc_w, &sc_h);
    int set = name >= MASK_NAMES + 12 * 10 ? 3 : (int)(name - MASK_NAMES) / 30;
    int w = sw * sc_w / set_w[set], h = sh * sc_h / set_h[set];
    if ((w == sw && h == sh) || w < 64 || h < 64)
        return obj;
    for (int i = 0; i < nfitted; i++) {
        if (fitted[i].name == name && fitted[i].src == obj && fitted[i].w == w && fitted[i].h == h) {
            /* Keep recently used masks at the back so LRU eviction never
             * reclaims an active frame mask. */
            if (i + 1 < nfitted) {
                Fitted hit = fitted[i];
                memmove(&fitted[i], &fitted[i + 1], sizeof fitted[0] * (size_t)(nfitted - 1 - i));
                fitted[nfitted - 1] = hit;
            }
            return fitted[nfitted - 1].obj;
        }
    }
    uint32_t o = 0, dobj = 0, data = 0, cap = 0;
    if (nfitted == (int)(sizeof fitted / sizeof fitted[0])) {
        o = fitted[0].obj;
        dobj = o + OBJ_SIZE;
        data = fitted[0].data;
        cap = fitted[0].cap;
        free(fitted[0].row);
        memmove(&fitted[0], &fitted[1], sizeof fitted[0] * (size_t)(nfitted - 1));
        nfitted--;
    }

    int16_t *src = decode(obj, sw, sh);
    int *cost_x = cut_costs(src, sw, sh, true), *cost_y = cut_costs(src, sw, sh, false);
    int *mx = malloc(sizeof *mx * (size_t)w), *my = malloc(sizeof *my * (size_t)h);
    plan_axis(sw, w, cost_x, mx);
    plan_axis(sh, h, cost_y, my);

    Buf rows = {0};
    uint32_t *off = malloc(sizeof *off * (size_t)h);
    int16_t *line = malloc(sizeof *line * (size_t)w);
    uint32_t table = 2u * (uint32_t)h;
    for (int y = 0; y < h; y++) {
        const int16_t *s = src + (size_t)my[y] * sw;
        for (int x = 0; x < w; x++)
            line[x] = s[mx[x]];
        off[y] = table + (uint32_t)rows.n;
        encode_row(&rows, line, w);
    }

    uint32_t len = table + (uint32_t)rows.n;
    if (!o) {
        o = mod_alloc(2 * OBJ_SIZE);
        dobj = o + OBJ_SIZE;
    }
    /* Reuse evicted mask storage and grow geometrically from 128 KiB so
     * repeated live window resizes keep mod_alloc strictly bounded. */
    if (cap < len) {
        uint32_t alloc = cap ? cap * 2 : 128u * 1024u;
        while (alloc < len)
            alloc *= 2;
        data = mod_alloc(alloc);
        cap = alloc;
    }
    memcpy(MEM + o, MEM + obj, OBJ_SIZE);
    WW(o + 8, (uint16_t)w);
    WW(o + 10, (uint16_t)h);
    WD(o + 12, dobj);
    memcpy(MEM + dobj, MEM + RD(obj + 12), OBJ_SIZE);
    WD(dobj + 4, len);
    WD(dobj + 9, data);
    /* rows past 64 KB cannot be named here; the replaced lookup reads off[] */
    for (int y = 0; y < h; y++)
        WW(data + 2 * y, off[y] <= 0xFFFF ? (uint16_t)off[y] : 0);
    memcpy(MEM + data + table, rows.b, rows.n);

    fitted[nfitted++] = (Fitted){name, obj, o, data, cap, w, h, off};
    INFO("frame: %s fitted from %dx%d to %dx%d (%u bytes)", (char *)MEM + name, sw, sh, w, h, len);
    free(src);
    free(cost_x);
    free(cost_y);
    free(mx);
    free(my);
    free(line);
    free(rows.b);
    return o;
}

/* Sets the picture size index from the screen width and loads the
 * corners; a width it does not know leaves the index alone. The 1024x768
 * pictures are the best start for fitting. */
MOD_REPLACE(FN_FRAME_PICTURES)
{
    uint32_t s = RD(SCREEN);
    int w = s ? (int16_t)RW(s + 4) : 640;
    if (w != 640 && w != 800 && w != 1024 && w != 1280)
        WB(FRAME_SIZE, 2);
    MOD_ORIGINAL(FN_FRAME_PICTURES);
}

/* Picture by name (EDX) from an archive (EAX) */
MOD_REPLACE(FN_PICTURE)
{
    uint32_t name = EDX;
    MOD_ORIGINAL(FN_PICTURE);
    if (name >= MASK_NAMES && name < MASK_NAMES_END && EAX) {
        EAX = fit(name, EAX);
    } else if (EAX && name && !strcmp((const char *)MEM + name, "patter01")) {
        /* Raw BitMap object: rect at +0x0c (w +0x10, h +0x12), data object at +0x14 */
        int pw = (int16_t)RW(EAX + 0x10), ph = (int16_t)RW(EAX + 0x12);
        uint32_t dobj = RD(EAX + 0x14);
        uint32_t px = dobj ? RD(dobj + 9) : 0;
        uint32_t len = dobj ? RD(dobj + 4) : 0;
        if (pw > 0 && ph > 0 && pw <= 256 && ph <= 256 && px && len >= (uint32_t)(pw * ph))
            video_set_panel_tile(px, pw, ph);
    }
}

/* Row lookup of the run-length bitmap class: EAX = bitmap, DX = row,
 * returns a pointer to the row's data */
MOD_REPLACE(FN_MASK_ROW)
{
    for (int i = 0; i < nfitted; i++) {
        const Fitted *f = &fitted[i];
        if (f->obj == EAX) {
            int y = (int16_t)DX;
            y = y < 0 ? 0 : y >= f->h ? f->h - 1 : y;
            EAX = f->data + f->row[y];
            MOD_RETURN(0);
        }
    }
    MOD_ORIGINAL(FN_MASK_ROW);
}
