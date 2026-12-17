/* DOS services (int 21h, int 2Fh) on top of host files.
 *
 * Every drive letter maps to the game directory. DOS names are matched
 * case-insensitively against the host file names. */
#define _GNU_SOURCE
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "rt.h"

#ifndef O_BINARY
#define O_BINARY 0
#endif

#ifdef _WIN32
#define mkdir(path, mode) mkdir(path)   /* no permission bits on Windows */
#endif

#define MAX_HANDLES 64

static int handles[MAX_HANDLES];     /* host fd, -1 = closed */
static uint8_t *vfiles[MAX_HANDLES]; /* virtual file data, NULL = host fd */
static size_t vfile_len[MAX_HANDLES], vfile_pos[MAX_HANDLES];
static char dos_cwd[256];            /* without drive and leading '\' */
static uint32_t dta_addr = PSP_BASE + 0x80;
static uint16_t last_error;

/* DOS code page 437, bytes 0x80-0xFF, for console output */
static const uint16_t cp437_hi[128] = {
    0x00c7, 0x00fc, 0x00e9, 0x00e2, 0x00e4, 0x00e0, 0x00e5, 0x00e7,
    0x00ea, 0x00eb, 0x00e8, 0x00ef, 0x00ee, 0x00ec, 0x00c4, 0x00c5,
    0x00c9, 0x00e6, 0x00c6, 0x00f4, 0x00f6, 0x00f2, 0x00fb, 0x00f9,
    0x00ff, 0x00d6, 0x00dc, 0x00a2, 0x00a3, 0x00a5, 0x20a7, 0x0192,
    0x00e1, 0x00ed, 0x00f3, 0x00fa, 0x00f1, 0x00d1, 0x00aa, 0x00ba,
    0x00bf, 0x2310, 0x00ac, 0x00bd, 0x00bc, 0x00a1, 0x00ab, 0x00bb,
    0x2591, 0x2592, 0x2593, 0x2502, 0x2524, 0x2561, 0x2562, 0x2556,
    0x2555, 0x2563, 0x2551, 0x2557, 0x255d, 0x255c, 0x255b, 0x2510,
    0x2514, 0x2534, 0x252c, 0x251c, 0x2500, 0x253c, 0x255e, 0x255f,
    0x255a, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550, 0x256c, 0x2567,
    0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256b,
    0x256a, 0x2518, 0x250c, 0x2588, 0x2584, 0x258c, 0x2590, 0x2580,
    0x03b1, 0x00df, 0x0393, 0x03c0, 0x03a3, 0x03c3, 0x00b5, 0x03c4,
    0x03a6, 0x0398, 0x03a9, 0x03b4, 0x221e, 0x03c6, 0x03b5, 0x2229,
    0x2261, 0x00b1, 0x2265, 0x2264, 0x2320, 0x2321, 0x00f7, 0x2248,
    0x00b0, 0x2219, 0x00b7, 0x221a, 0x207f, 0x00b2, 0x25a0, 0x00a0,
};

uint8_t dos_cp437_code(uint32_t c)
{
    if (c < 0x80)
        return (uint8_t)c;
    for (int i = 0; i < 128; i++)
        if (cp437_hi[i] == c)
            return (uint8_t)(0x80 + i);
    return '?';
}

/* one character as UTF-8 into out (room for 3 bytes), returns the length */
static int cp437_utf8(uint8_t b, char *out)
{
    uint32_t c = b < 0x80 ? b : cp437_hi[b - 0x80];
    if (c < 0x80) {
        out[0] = (char)c;
        return 1;
    }
    if (c < 0x800) {
        out[0] = (char)(0xC0 | (c >> 6));
        out[1] = (char)(0x80 | (c & 0x3F));
        return 2;
    }
    out[0] = (char)(0xE0 | (c >> 12));
    out[1] = (char)(0x80 | ((c >> 6) & 0x3F));
    out[2] = (char)(0x80 | (c & 0x3F));
    return 3;
}

static void console_write(FILE *f, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        char u[3];
        fwrite(u, 1, (size_t)cp437_utf8(p[i], u), f);
    }
    fflush(f);
}

void dos_text_utf8(const uint8_t *p, size_t n, char *out, size_t outsz)
{
    size_t k = 0;
    for (size_t i = 0; i < n; i++) {
        char u[3];
        int len = cp437_utf8(p[i], u);
        if (k + (size_t)len >= outsz)
            break;
        memcpy(out + k, u, (size_t)len);
        k += (size_t)len;
    }
    if (outsz)
        out[k] = 0;
}

/* Path translation */

static bool find_ci(const char *dir, const char *name, char *out, size_t outsz)
{
    DIR *d = opendir(dir[0] ? dir : ".");
    if (!d)
        return false;
    struct dirent *e;
    bool found = false;
    while ((e = readdir(d))) {
        if (!strcasecmp(e->d_name, name)) {
            snprintf(out, outsz, "%s", e->d_name);
            found = true;
            break;
        }
    }
    closedir(d);
    return found;
}

/* Build the host path for a DOS path. With must_exist false the last
 * component may be missing (for create/rename/mkdir); intermediate
 * directories always have to exist. */
static bool hidden_file(const char *dos)
{
    /* Without a native sound driver the game must not find the Miles
     * driver configuration; it then runs silently, as with no card. */
    if (opt_sound)
        return false;
    const char *base = strrchr(dos, '\\');
    base = base ? base + 1 : dos;
    return !strcasecmp(base, "DIG.INI") || !strcasecmp(base, "MDI.INI");
}

/* Paths of the game directory that live elsewhere: what ReSettlered II
 * brings (its maps) and what the game writes (kept in the player's data
 * folder, runtime/userdata.c). A mount is a directory or a file. */
typedef struct {
    char path[64];
    char *comp[8];
    int n;
    char host[1024];
} Mount;
static Mount mounts[16];
static int nmounts;

void dos_mount(const char *path, const char *host)
{
    if (nmounts == (int)(sizeof mounts / sizeof mounts[0]))
        fatal("too many DOS mounts");
    Mount *m = &mounts[nmounts++];
    snprintf(m->path, sizeof m->path, "%s", path);
    snprintf(m->host, sizeof m->host, "%s", host);
    m->n = 0;
    for (char *tok = strtok(m->path, "\\/"); tok && m->n < 8; tok = strtok(NULL, "\\/"))
        m->comp[m->n++] = tok;
    INFO("%s is %s", path, host);
}

/* The mount a path's first components name, and how many they are */
static const Mount *find_mount(char **comp, int n)
{
    for (int m = 0; m < nmounts; m++) {
        const Mount *mt = &mounts[m];
        if (mt->n == 0 || mt->n > n)
            continue;
        int i = 0;
        while (i < mt->n && !strcasecmp(comp[i], mt->comp[i]))
            i++;
        if (i == mt->n)
            return mt;
    }
    return NULL;
}

bool dos_to_host(const char *dos, char *host, size_t hostsz, bool must_exist)
{
    if (must_exist && hidden_file(dos))
        return false;
    char tmp[512];
    const char *p = dos;
    if (p[0] && p[1] == ':')
        p += 2;
    if (*p == '\\' || *p == '/')
        snprintf(tmp, sizeof tmp, "%s", p + 1);
    else if (dos_cwd[0])
        snprintf(tmp, sizeof tmp, "%s\\%s", dos_cwd, p);
    else
        snprintf(tmp, sizeof tmp, "%s", p);

    /* collapse into components, resolving . and .. */
    char *comp[64];
    int n = 0;
    for (char *tok = strtok(tmp, "\\/"); tok; tok = strtok(NULL, "\\/")) {
        if (!strcmp(tok, "."))
            continue;
        if (!strcmp(tok, "..")) {
            if (n)
                n--;
            continue;
        }
        if (n < 64)
            comp[n++] = tok;
    }

    for (int attempt = 0; attempt < 2; attempt++) {
        int first = 0;
        /* The CD's SOURCE_PATH (D:\S2\) points at the same files. */
        if (attempt == 1) {
            if (n > 1 && !strcasecmp(comp[0], "S2"))
                first = 1;
            else
                break;
        }
        char cur[1024];
        snprintf(cur, sizeof cur, "%s", game_dir);
        const Mount *mt = attempt == 0 ? find_mount(comp, n) : NULL;
        if (mt) {
            snprintf(cur, sizeof cur, "%s", mt->host);
            first = mt->n;
        }
        bool ok = true;
        for (int i = first; i < n; i++) {
            char real[sizeof ((struct dirent *)0)->d_name];
            size_t len = strlen(cur);
            if (find_ci(cur, comp[i], real, sizeof real)) {
                snprintf(cur + len, sizeof cur - len, "/%s", real);
            } else if (i == n - 1 && !must_exist) {
                snprintf(cur + len, sizeof cur - len, "/%s", comp[i]);
            } else {
                ok = false;
                break;
            }
        }
        if (ok) {
            snprintf(host, hostsz, "%s", cur);
            return true;
        }
    }
    return false;
}

static void read_dos_string(uint32_t lin, char *out, size_t outsz)
{
    size_t i = 0;
    for (; i + 1 < outsz; i++) {
        char c = (char)RB(lin + i);
        if (!c)
            break;
        out[i] = c;
    }
    out[i] = 0;
}

static int new_handle(int fd)
{
    for (int h = 5; h < MAX_HANDLES; h++) {
        if (handles[h] < 0 && !vfiles[h]) {
            handles[h] = fd;
            return h;
        }
    }
    return -1;
}

static int new_virtual_handle(uint8_t *data, size_t len)
{
    for (int h = 5; h < MAX_HANDLES; h++) {
        if (handles[h] < 0 && !vfiles[h]) {
            handles[h] = -1;
            vfiles[h] = data;
            vfile_len[h] = len;
            vfile_pos[h] = 0;
            return h;
        }
    }
    return -1;
}

static int host_fd(uint16_t h)
{
    return h < MAX_HANDLES ? handles[h] : -1;
}

static void set_error(Regs *r, uint16_t code)
{
    last_error = code;
    r->cf = 1;
    set_ax(r, code);
}

static uint16_t errno_to_dos(int e)
{
    switch (e) {
    case ENOENT: return 2;
    case ENOTDIR: return 3;
    case EMFILE: case ENFILE: return 4;
    case EACCES: case EPERM: case EEXIST: case EISDIR: return 5;
    case EBADF: return 6;
    case ENOMEM: return 8;
    default: return 5;
    }
}

static void dos_time(time_t t, uint16_t *dtime, uint16_t *ddate)
{
    struct tm tm;
    localtime_r(&t, &tm);
    *dtime = (uint16_t)((tm.tm_hour << 11) | (tm.tm_min << 5) | (tm.tm_sec / 2));
    int y = tm.tm_year + 1900 - 1980;
    if (y < 0)
        y = 0;
    *ddate = (uint16_t)((y << 9) | ((tm.tm_mon + 1) << 5) | tm.tm_mday);
}

/* Find first/next. The search state lives on the host side, keyed by
 * the DTA address the game passed. */
typedef struct {
    uint32_t dta;
    char dir[1024];
    char pattern[256];
    uint16_t attr;
    DIR *d;
    bool used;
} Search;
static Search searches[8];

static bool match83(const char *pat, const char *name)
{
    /* DOS wildcard semantics on 8.3 names: '*' eats to the end of the
     * part, '?' matches one char or nothing at the end of a part. */
    char pn[9] = {0}, pe[4] = {0}, nn[9] = {0}, ne[4] = {0};
    const char *dot = strrchr(name, '.');
    size_t bl = dot ? (size_t)(dot - name) : strlen(name);
    if (bl > 8 || (dot && strlen(dot + 1) > 3))
        return false;
    memcpy(nn, name, bl);
    if (dot)
        snprintf(ne, sizeof ne, "%s", dot + 1);
    const char *pd = strchr(pat, '.');
    size_t pl = pd ? (size_t)(pd - pat) : strlen(pat);
    if (pl > 8)
        pl = 8;
    memcpy(pn, pat, pl);
    if (pd)
        snprintf(pe, sizeof pe, "%s", pd + 1);
    else if (pl && pn[pl - 1] == '*')
        strcpy(pe, "*");
    for (int part = 0; part < 2; part++) {
        const char *p = part ? pe : pn, *s = part ? ne : nn;
        int len = part ? 3 : 8;
        for (int i = 0; i < len; i++) {
            if (p[i] == '*')
                break;
            char pc = p[i] ? (char)toupper((unsigned char)p[i]) : ' ';
            char sc = s[i] ? (char)toupper((unsigned char)s[i]) : ' ';
            if (pc == '?')
                continue;
            if (pc != sc)
                return false;
        }
    }
    return true;
}

static bool search_next(Search *s)
{
    struct dirent *e;
    while ((e = readdir(s->d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        if (!match83(s->pattern, e->d_name))
            continue;
        char full[1400];
        snprintf(full, sizeof full, "%s/%s", s->dir, e->d_name);
        struct stat st;
        if (stat(full, &st) != 0)
            continue;
        bool isdir = S_ISDIR(st.st_mode);
        if (isdir && !(s->attr & 0x10))
            continue;
        uint32_t d = s->dta;
        uint16_t t, dt;
        dos_time(st.st_mtime, &t, &dt);
        WB(d + 0x15, isdir ? 0x10 : 0x20);
        WW(d + 0x16, t);
        WW(d + 0x18, dt);
        WD(d + 0x1A, (uint32_t)st.st_size);
        char up[13];
        size_t k = 0;
        for (; e->d_name[k] && k < 12; k++)
            up[k] = (char)toupper((unsigned char)e->d_name[k]);
        up[k] = 0;
        for (k = 0; k < 13; k++)
            WB(d + 0x1E + k, k < strlen(up) ? up[k] : 0);
        return true;
    }
    return false;
}

static void find_first(Regs *r)
{
    char spec[256], host[1024];
    read_dos_string(regs_lin(r, r->ds, r->edx), spec, sizeof spec);
    char *sep = strrchr(spec, '\\');
    char dirpart[256], pat[256];
    if (sep) {
        snprintf(dirpart, sizeof dirpart, "%.*s", (int)(sep - spec), spec);
        snprintf(pat, sizeof pat, "%s", sep + 1);
    } else if (spec[0] && spec[1] == ':') {
        snprintf(dirpart, sizeof dirpart, "%.2s", spec);
        snprintf(pat, sizeof pat, "%s", spec + 2);
    } else {
        dirpart[0] = 0;
        snprintf(pat, sizeof pat, "%s", spec);
    }
    if (dirpart[0] == 0 || (strlen(dirpart) == 2 && dirpart[1] == ':')) {
        if (!dos_to_host(dirpart[0] ? dirpart : ".", host, sizeof host, true))
            snprintf(host, sizeof host, "%s", game_dir);
    } else if (!dos_to_host(dirpart, host, sizeof host, true)) {
        set_error(r, 3);
        return;
    }
    Search *s = NULL;
    for (int i = 0; i < 8; i++)
        if (searches[i].used && searches[i].dta == dta_addr)
            s = &searches[i];
    if (!s)
        for (int i = 0; i < 8 && !s; i++)
            if (!searches[i].used)
                s = &searches[i];
    if (!s)
        s = &searches[0];
    if (s->used && s->d)
        closedir(s->d);
    memset(s, 0, sizeof *s);
    s->used = true;
    s->dta = dta_addr;
    s->attr = R_CX(r);
    snprintf(s->dir, sizeof s->dir, "%s", host);
    snprintf(s->pattern, sizeof s->pattern, "%s", pat);
    s->d = opendir(host);
    if (!s->d || !search_next(s)) {
        /* free the slot as find_next does at the end of a search;
         * otherwise up to eight directories stayed open */
        if (s->d)
            closedir(s->d);
        s->d = NULL;
        s->used = false;
        set_error(r, 0x12);
        return;
    }
    r->cf = 0;
}

static void find_next(Regs *r)
{
    for (int i = 0; i < 8; i++) {
        Search *s = &searches[i];
        if (s->used && s->dta == dta_addr && s->d) {
            if (search_next(s)) {
                r->cf = 0;
                return;
            }
            closedir(s->d);
            s->d = NULL;
            s->used = false;
            break;
        }
    }
    set_error(r, 0x12);
}

/* How many files the game would list in a directory. The 8.3 rule of
 * the search above applies, so a file the game cannot see is not
 * counted. */
int dos_count(const char *dir, const char *pattern)
{
    char host[1024];
    if (!dos_to_host(dir, host, sizeof host, true))
        return 0;
    DIR *d = opendir(host);
    if (!d)
        return 0;
    int n = 0;
    struct dirent *e;
    while ((e = readdir(d)))
        if (strcmp(e->d_name, ".") && strcmp(e->d_name, "..") && match83(pattern, e->d_name))
            n++;
    closedir(d);
    return n;
}

/* PSP and environment */

void dos_init(int argc, char **argv)
{
    for (int h = 0; h < MAX_HANDLES; h++) {
        handles[h] = -1;
        vfiles[h] = NULL;
    }
    handles[0] = 0;
    handles[1] = 1;
    handles[2] = 2;

    uint32_t p = PSP_BASE;
    WW(p + 0x00, 0x20CD);
    WW(p + 0x02, 0xA000);
    WW(p + 0x2C, SEL_ENV);
    char tail[128] = "";
    size_t len = 0;
    for (int i = 0; i < argc; i++) {
        int w = snprintf(tail + len, sizeof tail - len, " %s", argv[i]);
        if (w < 0 || len + (size_t)w >= 126)
            break;
        len += (size_t)w;
    }
    WB(p + 0x80, (uint8_t)len);
    memcpy(MEM + p + 0x81, tail, len);
    WB(p + 0x81 + len, 0x0D);

    static const char env[] =
        "COMSPEC=C:\\COMMAND.COM\0"
        "PATH=C:\\\0"
        "DOS4GVM=@SETTLER2.VMC\0"
        "\0"
        "\x01\0"
        "C:\\S2.EXE\0";
    memcpy(MEM + ENV_BASE, env, sizeof env);
    INFO("game directory: %s", game_dir);
}

/* int 21h */

void dos_int21(Regs *r)
{
    uint8_t ah = R_AH(r);
    char path[256], host[1024];
    r->cf = 0;
    TRACE("int21 ah=%02x al=%02x bx=%04x cx=%04x edx=%08x", ah, R_AL(r), R_BX(r), R_CX(r), r->edx);
    switch (ah) {
    case 0x02: {
        uint8_t c = R_DL(r);
        console_write(stdout, &c, 1);
        set_al(r, R_DL(r));
        break;
    }
    case 0x06:
        if (R_DL(r) == 0xFF) {
            r->zf = 1;
            set_al(r, 0);
        } else {
            fputc(R_DL(r), stdout);
        }
        break;
    case 0x07: case 0x08: {
        Regs k = *r;
        k.eax = 0;
        input_int16(&k);
        set_al(r, R_AL(&k));
        break;
    }
    case 0x09: {
        uint32_t a = regs_lin(r, r->ds, r->edx);
        size_t n = 0;
        while (n < 4096 && RB(a + n) != '$')
            n++;
        console_write(stdout, MEM + a, n);
        break;
    }
    case 0x0B:
        set_al(r, 0);
        break;
    case 0x0D:
        break;
    case 0x0E:
        set_al(r, 26);
        break;
    case 0x19:
        set_al(r, 2);
        break;
    case 0x1A:
        dta_addr = regs_lin(r, r->ds, r->edx);
        break;
    case 0x25:
        if (r->rm) {
            WARN("real-mode int 21h/25h ignored");
        } else {
            /* DOS/4GW: AL = vector, DS:EDX = protected-mode handler */
            pm_vector_set(R_AL(r), r->ds, r->edx);
        }
        break;
    case 0x2A: {
        time_t t = time(NULL);
        struct tm tm;
        localtime_r(&t, &tm);
        set_cx(r, (uint16_t)(tm.tm_year + 1900));
        set_dx(r, (uint16_t)(((tm.tm_mon + 1) << 8) | tm.tm_mday));
        set_al(r, (uint8_t)tm.tm_wday);
        break;
    }
    case 0x2B: case 0x2D:
        set_al(r, 0);
        break;
    case 0x2C: {
        struct timespec ts;
        clock_gettime(CLOCK_REALTIME, &ts);
        struct tm tm;
        localtime_r(&ts.tv_sec, &tm);
        set_cx(r, (uint16_t)((tm.tm_hour << 8) | tm.tm_min));
        set_dx(r, (uint16_t)((tm.tm_sec << 8) | (ts.tv_nsec / 10000000)));
        break;
    }
    case 0x2F:
        r->es = SEL_DATA;
        r->ebx = dta_addr;
        break;
    case 0x30:
        set_ax(r, 0x1606);   /* DOS 6.22 */
        set_bx(r, 0xFF00);
        set_cx(r, 0);
        break;
    case 0x33:
        if (R_AL(r) == 0)
            set_dx(r, R_DX(r) & 0xFF00);
        break;
    case 0x35: {
        uint16_t sel;
        r->ebx = pm_vector_get(R_AL(r), &sel);
        r->es = sel;
        break;
    }
    case 0x36:
        set_ax(r, 64);
        set_bx(r, 0x7FFF);
        set_cx(r, 512);
        set_dx(r, 0xFFFF);
        break;
    case 0x38:
        if (R_AL(r) == 0) {
            uint32_t b = regs_lin(r, r->ds, r->edx);
            memset(MEM + b, 0, 34);
            WW(b, 1);                 /* European date order */
            WB(b + 2, 'D'); WB(b + 3, 'M'); WB(b + 7, '.');
            WB(b + 9, ','); WB(b + 11, '.'); WB(b + 13, ':');
            set_bx(r, 49);
        }
        break;
    case 0x39: case 0x3A: case 0x3B: {
        read_dos_string(regs_lin(r, r->ds, r->edx), path, sizeof path);
        if (ah == 0x3B) {
            if (!dos_to_host(path, host, sizeof host, true)) {
                set_error(r, 3);
                break;
            }
            const char *p = path;
            if (p[0] && p[1] == ':')
                p += 2;
            char cwd[sizeof dos_cwd];
            int n;
            if (*p == '\\')
                n = snprintf(cwd, sizeof cwd, "%s", p + 1);
            else if (dos_cwd[0])
                n = snprintf(cwd, sizeof cwd, "%s\\%s", dos_cwd, p);
            else
                n = snprintf(cwd, sizeof cwd, "%s", p);
            if (n < 0 || n >= (int)sizeof cwd) {
                set_error(r, 3);
                break;
            }
            memcpy(dos_cwd, cwd, sizeof cwd);
            size_t l = strlen(dos_cwd);
            while (l && dos_cwd[l - 1] == '\\')
                dos_cwd[--l] = 0;
            break;
        }
        if (!dos_to_host(path, host, sizeof host, ah == 0x3A)) {
            set_error(r, 3);
            break;
        }
        int rc = ah == 0x39 ? mkdir(host, 0755) : rmdir(host);
        if (rc != 0)
            set_error(r, errno_to_dos(errno));
        break;
    }
    case 0x3C: case 0x5B: {
        read_dos_string(regs_lin(r, r->ds, r->edx), path, sizeof path);
        if (!dos_to_host(path, host, sizeof host, false)) {
            set_error(r, 3);
            break;
        }
        int flags = O_RDWR | O_CREAT | O_BINARY | (ah == 0x5B ? O_EXCL : O_TRUNC);
        int fd = open(host, flags, 0644);
        if (fd < 0) {
            set_error(r, errno_to_dos(errno));
            break;
        }
        int h = new_handle(fd);
        if (h < 0) {
            close(fd);
            set_error(r, 4);
            break;
        }
        DEBUG("create %s -> %d", path, h);
        set_ax(r, (uint16_t)h);
        break;
    }
    case 0x3D: {
        read_dos_string(regs_lin(r, r->ds, r->edx), path, sizeof path);
        uint8_t *vdata = NULL;
        size_t vlen = 0;
        if (game_it_open(path, &vdata, &vlen)) {
            int h = new_virtual_handle(vdata, vlen);
            if (h < 0) {
                free(vdata);
                set_error(r, 4);
                break;
            }
            DEBUG("open %s -> %d (it)", path, h);
            set_ax(r, (uint16_t)h);
            break;
        }
        if (!dos_to_host(path, host, sizeof host, true)) {
            DEBUG("open %s: not found", path);
            set_error(r, 2);
            break;
        }
        static const int modes[] = {O_RDONLY, O_WRONLY, O_RDWR};
        int fd = open(host, modes[(R_AL(r) & 3) % 3] | O_BINARY);
        if (fd < 0 && (R_AL(r) & 3) != 0)
            fd = open(host, O_RDONLY | O_BINARY);  /* read-only game files */
        if (fd < 0) {
            set_error(r, errno_to_dos(errno));
            break;
        }
        int h = new_handle(fd);
        if (h < 0) {
            close(fd);
            set_error(r, 4);
            break;
        }
        DEBUG("open %s -> %d", path, h);
        set_ax(r, (uint16_t)h);
        break;
    }
    case 0x3E: {
        uint16_t h = R_BX(r);
        if (h < MAX_HANDLES && vfiles[h]) {
            free(vfiles[h]);
            vfiles[h] = NULL;
            vfile_len[h] = vfile_pos[h] = 0;
            handles[h] = -1;
            break;
        }
        int fd = host_fd(h);
        if (fd < 0) {
            set_error(r, 6);
            break;
        }
        if (h > 2)
            close(fd);
        handles[h] = -1;
        break;
    }
    case 0x3F: {
        uint32_t n = r->rm ? R_CX(r) : r->ecx;
        uint32_t buf = regs_lin(r, r->ds, r->edx);
        uint16_t h = R_BX(r);
        if (h < MAX_HANDLES && vfiles[h]) {
            size_t avail = vfile_pos[h] < vfile_len[h] ? vfile_len[h] - vfile_pos[h] : 0;
            uint32_t got = n < avail ? n : (uint32_t)avail;
            if (got)
                memcpy(MEM + buf, vfiles[h] + vfile_pos[h], got);
            vfile_pos[h] += got;
            r->eax = got;
            break;
        }
        int fd = host_fd(h);
        if (fd < 0) {
            set_error(r, 6);
            break;
        }
        if (h == 0) {
            r->eax = 0;
            break;
        }
        ssize_t got = read(fd, MEM + buf, n);
        if (got < 0) {
            set_error(r, errno_to_dos(errno));
            break;
        }
        r->eax = (uint32_t)got;
        break;
    }
    case 0x40: {
        if (R_BX(r) < MAX_HANDLES && vfiles[R_BX(r)]) {
            set_error(r, 1);
            break;
        }
        int fd = host_fd(R_BX(r));
        if (fd < 0) {
            set_error(r, 6);
            break;
        }
        uint32_t n = r->rm ? R_CX(r) : r->ecx;
        uint32_t buf = regs_lin(r, r->ds, r->edx);
        if (n == 0) {
            off_t pos = lseek(fd, 0, SEEK_CUR);
            if (pos >= 0 && R_BX(r) > 2 && ftruncate(fd, pos) != 0)
                WARN("truncate failed");
            r->eax = 0;
            break;
        }
        if (R_BX(r) == 1 || R_BX(r) == 2) {
            console_write(R_BX(r) == 1 ? stdout : stderr, MEM + buf, n);
            r->eax = n;
            break;
        }
        ssize_t put = write(fd, MEM + buf, n);
        if (put < 0) {
            set_error(r, errno_to_dos(errno));
            break;
        }
        r->eax = (uint32_t)put;
        break;
    }
    case 0x41: {
        read_dos_string(regs_lin(r, r->ds, r->edx), path, sizeof path);
        if (!dos_to_host(path, host, sizeof host, true)) {
            set_error(r, 2);
            break;
        }
        if (unlink(host) != 0)
            set_error(r, errno_to_dos(errno));
        break;
    }
    case 0x42: {
        uint16_t h = R_BX(r);
        int32_t off = (int32_t)(((uint32_t)R_CX(r) << 16) | R_DX(r));
        int whence = R_AL(r) == 0 ? SEEK_SET : R_AL(r) == 1 ? SEEK_CUR : SEEK_END;
        if (h < MAX_HANDLES && vfiles[h]) {
            int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ?
                (int64_t)vfile_pos[h] : (int64_t)vfile_len[h];
            int64_t pos = base + off;
            if (pos < 0) {
                set_error(r, 0x19);
                break;
            }
            vfile_pos[h] = (size_t)pos;
            uint32_t p = (uint32_t)pos;
            set_ax(r, (uint16_t)(p & 0xFFFF));
            set_dx(r, (uint16_t)(p >> 16));
            break;
        }
        int fd = host_fd(h);
        if (fd < 0) {
            set_error(r, 6);
            break;
        }
        off_t pos = lseek(fd, off, whence);
        if (pos < 0) {
            set_error(r, 0x19);
            break;
        }
        set_ax(r, (uint16_t)(pos & 0xFFFF));
        set_dx(r, (uint16_t)(pos >> 16));
        break;
    }
    case 0x43: {
        read_dos_string(regs_lin(r, r->ds, r->edx), path, sizeof path);
        struct stat st;
        if (!dos_to_host(path, host, sizeof host, true) || stat(host, &st) != 0) {
            set_error(r, 2);
            break;
        }
        if (R_AL(r) == 0)
            set_cx(r, S_ISDIR(st.st_mode) ? 0x10 : 0x20);
        break;
    }
    case 0x44: {
        uint8_t al = R_AL(r);
        if (al == 0x00) {
            uint16_t h = R_BX(r);
            if (h < MAX_HANDLES && vfiles[h]) {
                set_dx(r, 0x0002);
                break;
            }
            if (host_fd(h) < 0) {
                set_error(r, 6);
                break;
            }
            set_dx(r, h <= 2 ? 0x80D3 : 0x0002);
        } else if (al == 0x01) {
        } else if (al == 0x08) {
            set_ax(r, 1);
        } else if (al == 0x09) {
            set_dx(r, 0);
        } else if (al == 0x0E) {
            set_al(r, 0);
        } else {
            DEBUG("ioctl %02x ignored", al);
        }
        break;
    }
    case 0x45: {
        uint16_t h = R_BX(r);
        if (h < MAX_HANDLES && vfiles[h]) {
            uint8_t *copy = malloc(vfile_len[h]);
            if (!copy) {
                set_error(r, 8);
                break;
            }
            memcpy(copy, vfiles[h], vfile_len[h]);
            int nh = new_virtual_handle(copy, vfile_len[h]);
            if (nh < 0) {
                free(copy);
                set_error(r, 4);
                break;
            }
            vfile_pos[nh] = vfile_pos[h];
            set_ax(r, (uint16_t)nh);
            break;
        }
        int fd = host_fd(h);
        if (fd < 0) {
            set_error(r, 6);
            break;
        }
        int nfd = dup(fd);
        int nh = nfd >= 0 ? new_handle(nfd) : -1;
        if (nh < 0) {
            if (nfd >= 0)
                close(nfd);
            set_error(r, 4);
            break;
        }
        set_ax(r, (uint16_t)nh);
        break;
    }
    case 0x47: {
        uint32_t b = regs_lin(r, r->ds, r->esi);
        size_t l = strlen(dos_cwd);
        for (size_t i = 0; i <= l; i++)
            WB(b + i, (uint8_t)toupper((unsigned char)dos_cwd[i]));
        break;
    }
    case 0x48: {
        uint16_t seg, sel;
        if (!dosmem_alloc(R_BX(r), &seg, &sel)) {
            set_bx(r, (uint16_t)dosmem_largest());
            set_error(r, 8);
            break;
        }
        /* DOS/4GW returns the block's selector in protected mode */
        set_ax(r, r->rm ? seg : sel);
        break;
    }
    case 0x49: {
        /* ES holds the selector in protected mode, the segment in real mode */
        int b = dosmem_find(r->es, r->rm);
        if (b < 0)
            set_error(r, 9);
        else
            dosmem_free(b);
        break;
    }
    case 0x4A:
        break;
    case 0x4C:
        rt_exit(R_AL(r));
        break;
    case 0x4E:
        find_first(r);
        break;
    case 0x4F:
        find_next(r);
        break;
    case 0x56: {
        char np[256], nhost[1024];
        read_dos_string(regs_lin(r, r->ds, r->edx), path, sizeof path);
        read_dos_string(regs_lin(r, r->es, r->edi), np, sizeof np);
        if (!dos_to_host(path, host, sizeof host, true) || !dos_to_host(np, nhost, sizeof nhost, false)) {
            set_error(r, 2);
            break;
        }
        if (rename(host, nhost) != 0)
            set_error(r, errno_to_dos(errno));
        break;
    }
    case 0x57: {
        if (R_BX(r) < MAX_HANDLES && vfiles[R_BX(r)]) {
            if (R_AL(r) == 0) {
                set_cx(r, 0);
                set_dx(r, 0);
            }
            break;
        }
        int fd = host_fd(R_BX(r));
        if (fd < 0) {
            set_error(r, 6);
            break;
        }
        if (R_AL(r) == 0) {
            struct stat st;
            if (fstat(fd, &st) != 0) {
                set_error(r, errno_to_dos(errno));
                break;
            }
            uint16_t t, d;
            dos_time(st.st_mtime, &t, &d);
            set_cx(r, t);
            set_dx(r, d);
        }
        break;
    }
    case 0x59:
        set_ax(r, last_error);
        set_bx(r, 0x0101);
        set_cx(r, 0);
        break;
    case 0x62:
        set_bx(r, r->rm ? PSP_SEG : SEL_PSP);
        break;
    case 0xFF:
        if (R_AX(r) == 0xFF00 && R_DX(r) == 0x0078) {
            /* DOS/4G installation check used by the Watcom startup */
            r->eax = 0x4734FFFF;
            break;
        }
        set_error(r, 1);
        break;
    default:
        WARN("unhandled int 21h function %02xh (al=%02x)", ah, R_AL(r));
        set_error(r, 1);
        break;
    }
}

/* int 2Fh: only answers the installation checks the game makes. */
void dos_int2f(Regs *r)
{
    switch (R_AX(r)) {
    case 0x1500:             /* MSCDEX: no CD-ROM drives */
        set_bx(r, 0);
        break;
    case 0x1600:             /* not running under Windows */
        set_al(r, 0);
        break;
    case 0x1687:             /* DPMI host check from protected mode */
        set_ax(r, 0x1687);
        break;
    default:
        DEBUG("int 2Fh ax=%04x ignored", R_AX(r));
        break;
    }
}
