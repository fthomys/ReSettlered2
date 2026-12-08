/* Memory, strings, hash maps and files for the recompiler. */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recomp.h"

static void default_fatal(const char *msg)
{
    fprintf(stderr, "error: %s\n", msg);
    exit(1);
}

void (*rc_fatal_handler)(const char *msg) = default_fatal;

_Noreturn void rc_fatal(const char *fmt, ...)
{
    char msg[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg, sizeof msg, fmt, ap);
    va_end(ap);
    rc_fatal_handler(msg);
    abort();
}

void *xmalloc(size_t n)
{
    void *p = malloc(n ? n : 1);
    if (!p)
        rc_fatal("out of memory");
    return p;
}

void *xcalloc(size_t n, size_t m)
{
    void *p = calloc(n ? n : 1, m ? m : 1);
    if (!p)
        rc_fatal("out of memory");
    return p;
}

void *xrealloc(void *p, size_t n)
{
    p = realloc(p, n ? n : 1);
    if (!p)
        rc_fatal("out of memory");
    return p;
}

char *xstrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    return memcpy(xmalloc(n), s, n);
}

/* ---- arena ---- */

typedef struct Block {
    struct Block *next;
    size_t used, cap;
    char data[];
} Block;

static Block *arena;

static void *arena_alloc(size_t n)
{
    n = (n + 7) & ~(size_t)7;
    if (!arena || arena->used + n > arena->cap) {
        size_t cap = n > (1u << 20) ? n : (1u << 20);
        Block *b = xmalloc(sizeof *b + cap);
        b->next = arena;
        b->used = 0;
        b->cap = cap;
        arena = b;
    }
    void *p = arena->data + arena->used;
    arena->used += n;
    return p;
}

void arena_reset(void)
{
    while (arena) {
        Block *n = arena->next;
        free(arena);
        arena = n;
    }
}

char *avf(const char *fmt, va_list ap)
{
    va_list ap2;
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);
    char *s = arena_alloc((size_t)n + 1);
    vsnprintf(s, (size_t)n + 1, fmt, ap);
    return s;
}

char *af(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    char *s = avf(fmt, ap);
    va_end(ap);
    return s;
}

char *astrdup(const char *s)
{
    size_t n = strlen(s) + 1;
    return memcpy(arena_alloc(n), s, n);
}

char *astr_replace(const char *s, const char *old, const char *rep)
{
    size_t ol = strlen(old), rl = strlen(rep), count = 0;
    for (const char *p = s; (p = strstr(p, old)); p += ol)
        count++;
    char *out = arena_alloc(strlen(s) + count * rl + 1), *o = out;
    const char *p = s, *q;
    while ((q = strstr(p, old))) {
        memcpy(o, p, (size_t)(q - p));
        o += q - p;
        memcpy(o, rep, rl);
        o += rl;
        p = q + ol;
    }
    strcpy(o, p);
    return out;
}

char *ajoin(char **parts, size_t n, const char *sep)
{
    size_t len = 1, sl = strlen(sep);
    for (size_t i = 0; i < n; i++)
        len += strlen(parts[i]) + (i ? sl : 0);
    char *out = arena_alloc(len), *o = out;
    for (size_t i = 0; i < n; i++) {
        if (i) {
            memcpy(o, sep, sl);
            o += sl;
        }
        size_t k = strlen(parts[i]);
        memcpy(o, parts[i], k);
        o += k;
    }
    *o = 0;
    return out;
}

/* ---- Buf ---- */

void buf_addn(Buf *b, const char *s, size_t n)
{
    if (b->len + n + 1 > b->cap) {
        b->cap = (b->len + n + 1) * 2;
        b->s = xrealloc(b->s, b->cap);
    }
    memcpy(b->s + b->len, s, n);
    b->len += n;
    b->s[b->len] = 0;
}

void buf_add(Buf *b, const char *s)
{
    buf_addn(b, s, strlen(s));
}

void buf_addf(Buf *b, const char *fmt, ...)
{
    va_list ap, ap2;
    va_start(ap, fmt);
    va_copy(ap2, ap);
    int n = vsnprintf(NULL, 0, fmt, ap2);
    va_end(ap2);
    if (b->len + (size_t)n + 1 > b->cap) {
        b->cap = (b->len + (size_t)n + 1) * 2;
        b->s = xrealloc(b->s, b->cap);
    }
    vsnprintf(b->s + b->len, (size_t)n + 1, fmt, ap);
    b->len += (size_t)n;
    va_end(ap);
}

void buf_free(Buf *b)
{
    free(b->s);
    b->s = NULL;
    b->len = b->cap = 0;
}

/* ---- U32Vec ---- */

void vec_push(U32Vec *v, uint32_t x)
{
    if (v->n == v->cap) {
        v->cap = v->cap ? v->cap * 2 : 4;
        v->v = xrealloc(v->v, v->cap * sizeof *v->v);
    }
    v->v[v->n++] = x;
}

bool vec_has(const U32Vec *v, uint32_t x)
{
    for (size_t i = 0; i < v->n; i++)
        if (v->v[i] == x)
            return true;
    return false;
}

/* ---- Map ---- */

static size_t slot_of(uint32_t k, size_t cap)
{
    return (size_t)((k * 0x9E3779B1u) ^ (k >> 15)) & (cap - 1);
}

static void map_grow(Map *m)
{
    size_t oc = m->cap;
    uint32_t *ok = m->keys;
    void **ov = m->vals;
    uint8_t *os = m->state;
    m->cap = oc ? oc * 2 : 64;
    m->keys = xcalloc(m->cap, sizeof *m->keys);
    m->vals = xcalloc(m->cap, sizeof *m->vals);
    m->state = xcalloc(m->cap, 1);
    m->n = m->used = 0;
    for (size_t i = 0; i < oc; i++)
        if (os[i] == 1)
            map_put(m, ok[i], ov[i]);
    free(ok);
    free(ov);
    free(os);
}

static size_t map_find(const Map *m, uint32_t k)
{
    if (!m->cap)
        return (size_t)-1;
    for (size_t i = slot_of(k, m->cap);; i = (i + 1) & (m->cap - 1)) {
        if (m->state[i] == 0)
            return (size_t)-1;
        if (m->state[i] == 1 && m->keys[i] == k)
            return i;
    }
}

void *map_get(const Map *m, uint32_t k)
{
    size_t i = map_find(m, k);
    return i == (size_t)-1 ? NULL : m->vals[i];
}

bool map_has(const Map *m, uint32_t k)
{
    return map_find(m, k) != (size_t)-1;
}

void map_put(Map *m, uint32_t k, void *v)
{
    size_t i = map_find(m, k);
    if (i != (size_t)-1) {
        m->vals[i] = v;
        return;
    }
    if ((m->used + 1) * 2 > m->cap)
        map_grow(m);
    for (i = slot_of(k, m->cap); m->state[i] == 1; i = (i + 1) & (m->cap - 1))
        ;
    if (m->state[i] == 0)
        m->used++;
    m->state[i] = 1;
    m->keys[i] = k;
    m->vals[i] = v;
    m->n++;
}

void map_del(Map *m, uint32_t k)
{
    size_t i = map_find(m, k);
    if (i != (size_t)-1) {
        m->state[i] = 2;
        m->n--;
    }
}

void map_clear(Map *m)
{
    if (m->cap) {
        memset(m->state, 0, m->cap);
        m->n = m->used = 0;
    }
}

void map_free(Map *m)
{
    free(m->keys);
    free(m->vals);
    free(m->state);
    memset(m, 0, sizeof *m);
}

int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

long find_u32(const uint32_t *v, size_t n, uint32_t x)
{
    size_t lo = 0, hi = n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (v[mid] < x)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < n && v[lo] == x ? (long)lo : -1;
}

bool str_in(const char *s, const char *const *list)
{
    for (; *list; list++)
        if (!strcmp(s, *list))
            return true;
    return false;
}

uint32_t *map_sorted_keys(const Map *m, size_t *n)
{
    uint32_t *k = xmalloc((m->n ? m->n : 1) * sizeof *k);
    size_t j = 0;
    for (size_t i = 0; i < m->cap; i++)
        if (m->state[i] == 1)
            k[j++] = m->keys[i];
    qsort(k, j, sizeof *k, cmp_u32);
    *n = j;
    return k;
}

/* ---- files ---- */

bool read_file(const char *path, uint8_t **data, size_t *size)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        return false;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *buf = xmalloc((size_t)n + 1);
    if (n < 0 || fread(buf, 1, (size_t)n, f) != (size_t)n) {
        free(buf);
        fclose(f);
        return false;
    }
    buf[n] = 0;
    fclose(f);
    *data = buf;
    *size = (size_t)n;
    return true;
}

bool write_if_changed(const char *path, const char *text, size_t len)
{
    uint8_t *old;
    size_t oldn;
    if (read_file(path, &old, &oldn)) {
        bool same = oldn == len && !memcmp(old, text, len);
        free(old);
        if (same)
            return false;
    }
    FILE *f = fopen(path, "wb");
    if (!f || fwrite(text, 1, len, f) != len)
        rc_fatal("cannot write %s", path);
    /* the last buffered part is written here; on a full disk this is
     * where the error shows, and a cut file would only fail later */
    if (fclose(f))
        rc_fatal("cannot write %s", path);
    return true;
}

char *find_file(const char *dir, const char *name)
{
    DIR *d = opendir(dir);
    if (!d)
        return NULL;
    struct dirent *e;
    char *res = NULL;
    while ((e = readdir(d))) {
        const char *a = e->d_name, *b = name;
        while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b))
            a++, b++;
        if (!*a && !*b) {
            size_t n = strlen(dir) + strlen(e->d_name) + 2;
            res = xmalloc(n);
            snprintf(res, n, "%s/%s", dir, e->d_name);
            break;
        }
    }
    closedir(d);
    return res;
}
