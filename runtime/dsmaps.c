/* The free-game maps of Die Siedler DS, taken from the player's cartridge
 * image into dsmaps/ in the data folder, where patches/s2/maps.c lists
 * them in the map chooser's "Siedler DS" section.
 *
 * The DS version keeps the PC game's files in its NitroFS file system,
 * unpacked. Next to the PC maps it has 107 own maps (.swd) that no PC
 * version ships, in data/worlds and data/flodder. They are in the PC
 * format and run in the PC game as they are. On the way this repairs what
 * would keep the PC game from showing a map:
 *
 * - file names longer than DOS's 8.3 (4FUERSTEN.SWD): the game's directory
 *   search does not see them, so they get a shorter name;
 * - a header whose width and height disagree with the map data
 *   (LAVALND1): the chooser shows the header, the game plays the data, so
 *   the header takes the data's size;
 * - the same map twice under two names (INSEL4 is INSEL): written once.
 *
 * The DS version also has music of its own, two WAV files in data/music
 * (menu.wav, game.wav). They go into dsmusic/ next to dsmaps/, where
 * dsmusic.c plays them with the music setting "Siedler DS".
 *
 * The cartridge image is only read. The maps and the music belong to its
 * owner and are never part of the repository. */
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include <SDL3/SDL.h>

#include "rt.h"

#define SIGNATURE "WORLD_V1.0"
/* where the map data starts: after the fixed header and the area table */
#define DATA_HEADER (92 + 250 * 9)
#define BLOCKS 14

typedef struct {
    char path[256];
    uint32_t fid;
} RomFile;

typedef struct {
    FILE *f;
    uint64_t size;              /* of the image file */
    uint8_t visited[0x1000 / 8];    /* directories rom_walk has entered */
    uint8_t *fnt;
    uint32_t fnt_len;
    uint8_t *fat;
    uint32_t nfat;
    RomFile *files;
    size_t nfiles, cap;
    uint32_t music_fid[2];      /* data/music/menu.wav, game.wav */
    bool music_found[2];
} Rom;

static const char *const music_rom[2] = {"data/music/menu.wav", "data/music/game.wav"};
static const char *const music_file[2] = {"MENU.WAV", "GAME.WAV"};

static uint16_t le16(const uint8_t *p)
{
    return (uint16_t)(p[0] | p[1] << 8);
}

static uint32_t le32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

/* Lengths come from the image itself; one that reaches past its end
 * would otherwise ask malloc for up to 4 GiB first */
static uint8_t *rom_read(Rom *r, uint32_t off, uint32_t len)
{
    if ((uint64_t)off + len > r->size)
        return NULL;
    uint8_t *buf = malloc(len ? len : 1);
    if (!buf || fseek(r->f, (long)off, SEEK_SET) || fread(buf, 1, len, r->f) != len) {
        free(buf);
        return NULL;
    }
    return buf;
}

/* data/worlds/X.SWD or data/flodder/X.SWD, in any case */
static bool is_map(const char *path)
{
    const char *slash = strrchr(path, '/');
    size_t n = strlen(path);
    if (!slash || n < 4 || strcasecmp(path + n - 4, ".swd"))
        return false;
    size_t dir = (size_t)(slash - path);
    return (dir == 11 && !strncasecmp(path, "data/worlds", 11)) ||
           (dir == 12 && !strncasecmp(path, "data/flodder", 12));
}

/* The name table: one 8-byte entry per directory (offset of its names,
 * id of its first file); a name byte holds the length, bit 7 marks a
 * subdirectory, whose id follows the name. */
static bool rom_walk(Rom *r, uint16_t dir_id, const char *path, int depth)
{
    uint32_t entry = 8u * (dir_id & 0xFFFu);
    if (depth > 16 || entry + 8 > r->fnt_len)
        return false;
    /* The directories form a tree, so each is entered once. A damaged
     * image whose entries point back up would otherwise be walked again
     * and again, about 1000^16 times within the depth limit. */
    uint8_t bit = (uint8_t)(1u << (dir_id & 7u));
    if (r->visited[(dir_id & 0xFFFu) >> 3] & bit)
        return false;
    r->visited[(dir_id & 0xFFFu) >> 3] |= bit;
    uint32_t p = le32(r->fnt + entry);
    uint32_t fid = le16(r->fnt + entry + 4);
    while (p < r->fnt_len && r->fnt[p]) {
        uint8_t kind = r->fnt[p];
        uint32_t len = kind & 0x7Fu;
        if (p + 1 + len > r->fnt_len)
            return false;
        char name[256];
        snprintf(name, sizeof name, "%s%.*s", path, (int)len, (const char *)r->fnt + p + 1);
        p += 1 + len;
        if (kind & 0x80) {
            if (p + 2 > r->fnt_len)
                return false;
            uint16_t child = le16(r->fnt + p);
            p += 2;
            char sub[256];
            snprintf(sub, sizeof sub, "%s/", name);
            if (!rom_walk(r, child, sub, depth + 1))
                return false;
            continue;
        }
        for (int k = 0; k < 2; k++)
            if (!strcasecmp(name, music_rom[k])) {
                r->music_fid[k] = fid;
                r->music_found[k] = true;
            }
        if (is_map(name)) {
            if (r->nfiles == r->cap) {
                r->cap = r->cap ? r->cap * 2 : 128;
                RomFile *grown = realloc(r->files, r->cap * sizeof *r->files);
                if (!grown)
                    return false;
                r->files = grown;
            }
            snprintf(r->files[r->nfiles].path, sizeof r->files[0].path, "%s", name);
            r->files[r->nfiles++].fid = fid;
        }
        fid++;
    }
    return true;
}

static int by_path(const void *a, const void *b)
{
    return strcmp(((const RomFile *)a)->path, ((const RomFile *)b)->path);
}

/* The map's size from its data, or why it is not a map the game takes */
static const char *check_map(const uint8_t *d, size_t n, unsigned *w, unsigned *h,
                             char *why, size_t whysz)
{
    if (n < 10 || memcmp(d, SIGNATURE, 10))
        return "no WORLD_V1.0 signature";
    if (n < DATA_HEADER + 10)
        return "cut short";
    *w = le16(d + DATA_HEADER + 6);
    *h = le16(d + DATA_HEADER + 8);
    if (le16(d + DATA_HEADER) != 0x2711 || !*w || !*h)
        return "no map data header";
    size_t p = DATA_HEADER + 10;
    for (int i = 0; i < BLOCKS; i++) {
        if (p + 16 > n) {
            snprintf(why, whysz, "block %d missing", i);
            return why;
        }
        uint32_t size = le32(d + p + 12);
        if (le16(d + p) != 0x2710 || le16(d + p + 6) != *w || le16(d + p + 8) != *h ||
            size != *w * *h) {
            snprintf(why, whysz, "block %d does not fit the map", i);
            return why;
        }
        p += 16 + (size_t)size;
    }
    if (p >= n)
        return "cut short after the blocks";
    return NULL;
}

static bool taken(char (*names)[13], size_t n, const char *name)
{
    for (size_t i = 0; i < n; i++)
        if (!strcmp(names[i], name))
            return true;
    return false;
}

/* An 8.3 name the game's directory search sees and no other map has */
static void short_name(const char *file, char (*names)[13], size_t nnames, char out[13])
{
    const char *dot = strrchr(file, '.');
    size_t len = dot && dot != file ? (size_t)(dot - file) : strlen(file);
    char stem[512];
    size_t k = 0;
    for (size_t i = 0; i < len && k + 2 < sizeof stem; i++) {
        unsigned char c = (unsigned char)file[i];
        if (c == 0xDF) {        /* the names are Latin-1; upper case of ß is SS */
            stem[k++] = 'S';
            stem[k++] = 'S';
            continue;
        }
        c = (unsigned char)toupper(c);
        if ((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-')
            stem[k++] = (char)c;
    }
    stem[k] = 0;
    if (!k)
        strcpy(stem, "MAP");
    /* Vowels go first from the back (4FUERSTEN -> 4FUERSTN), so the name
     * stays readable; what is still too long is cut. */
    while (strlen(stem) > 8) {
        int cut = -1;
        for (int i = 1; stem[i]; i++)
            if (strchr("AEIOU", stem[i]))
                cut = i;
        if (cut < 0)
            stem[8] = 0;
        else
            memmove(stem + cut, stem + cut + 1, strlen(stem + cut));
    }
    char base[9];
    snprintf(base, sizeof base, "%s", stem);
    for (int num = 1;; num++) {
        snprintf(out, 13, "%s.SWD", stem);
        if (!taken(names, nnames, out))
            return;
        char digits[12];
        snprintf(digits, sizeof digits, "%d", num);
        snprintf(stem, sizeof stem, "%.*s%s", (int)(8 - strlen(digits)), base, digits);
    }
}

/* a line on stdout, for the player who ran --ds-maps, and in the log */
static void say(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    printf("%s\n", line);
    INFO("ds maps: %s", line);
}

/* s padded with spaces to width characters (UTF-8 counts by character) */
static const char *pad(const char *s, int width, char *out, size_t outsz)
{
    int chars = 0;
    for (const char *c = s; *c; c++)
        if ((*c & 0xC0) != 0x80)
            chars++;
    snprintf(out, outsz, "%s%*s", s, chars < width ? width - chars : 0, "");
    return out;
}

/* The two music pieces into dsmusic/ beside out_dir. The maps are the
 * main thing, so a piece that cannot be copied is only reported. */
static void import_music(Rom *r, const char *out_dir)
{
    char dir[1300];
    snprintf(dir, sizeof dir, "%s", out_dir);
    /* the data folder from SDL ends in a backslash on Windows; with only
     * '/' looked for, dsmusic/ landed in the current directory and the
     * game never found the music */
    char *slash = strrchr(dir, '/');
    char *back = strrchr(dir, '\\');
    if (back && (!slash || back > slash))
        slash = back;
    snprintf(slash ? slash + 1 : dir, sizeof dir - (size_t)(slash ? slash + 1 - dir : 0), "dsmusic");
    if (!r->music_found[0] || !r->music_found[1]) {
        say("no music in this cartridge image");
        return;
    }
    if (!SDL_CreateDirectory(dir)) {
        say("cannot create %s: %s", dir, SDL_GetError());
        return;
    }
    for (int k = 0; k < 2; k++) {
        uint32_t fid = r->music_fid[k];
        if (fid >= r->nfat) {
            say("skipped %s: not in the allocation table", music_rom[k]);
            continue;
        }
        uint32_t start = le32(r->fat + 8 * fid), end = le32(r->fat + 8 * fid + 4);
        uint8_t *d = end > start ? rom_read(r, start, end - start) : NULL;
        size_t n = end - start;
        if (!d || n < 12 || memcmp(d, "RIFF", 4) || memcmp(d + 8, "WAVE", 4)) {
            say("skipped %s: not a WAV file", music_rom[k]);
            free(d);
            continue;
        }
        char path[1400];
        snprintf(path, sizeof path, "%s/%s", dir, music_file[k]);
        FILE *f = fopen(path, "wb");
        bool ok = f && fwrite(d, 1, n, f) == n;
        if (f && fclose(f))
            ok = false;
        free(d);
        say(ok ? "%-12s music, %u KB" : "cannot write %s", ok ? music_file[k] : path,
            (unsigned)(n / 1024));
    }
}

int dsmaps_import(const char *nds, const char *out_dir, char *err, size_t errsz)
{
    Rom r = {0};
    int written = LAUNCH_NOT_DS;
    uint8_t **kept = NULL;      /* maps written so far, to find a map twice */
    size_t *kept_size = NULL;
    char (*names)[13] = NULL;
    char (*from)[256] = NULL;
    uint8_t head[0x50];

    r.f = fopen(nds, "rb");
    if (!r.f) {
        snprintf(err, errsz, "cannot open %s", nds);
        return LAUNCH_NOT_DS;
    }
    if (fread(head, 1, sizeof head, r.f) != sizeof head) {
        snprintf(err, errsz, "%s: too short for a DS cartridge image", nds);
        goto out;
    }
    char title[13], code[5];
    snprintf(title, sizeof title, "%.12s", (const char *)head);
    snprintf(code, sizeof code, "%.4s", (const char *)head + 12);
    /* another file is turned away before anything its header claims is read */
    if (strcmp(title, "THE SETTLERS")) {
        snprintf(err, errsz, "%s: not a cartridge image of Die Siedler DS", nds);
        goto out;
    }
    long end = fseek(r.f, 0, SEEK_END) ? -1 : ftell(r.f);
    r.size = end > 0 ? (uint64_t)end : 0;
    r.fnt_len = le32(head + 0x44);
    uint32_t fat_len = le32(head + 0x4C);
    r.fnt = rom_read(&r, le32(head + 0x40), r.fnt_len);
    r.fat = rom_read(&r, le32(head + 0x48), fat_len);
    r.nfat = fat_len / 8;
    if (!r.fnt || !r.fat || !rom_walk(&r, 0xF000, "", 0)) {
        snprintf(err, errsz, "%s: not a readable DS cartridge image", nds);
        goto out;
    }
    if (strcmp(title, "THE SETTLERS") || !r.nfiles) {
        snprintf(err, errsz, "%s: not a cartridge image of Die Siedler DS", nds);
        goto out;
    }
    if (!SDL_CreateDirectory(out_dir)) {
        snprintf(err, errsz, "cannot create %s: %s", out_dir, SDL_GetError());
        written = LAUNCH_NOT_SAVED;
        goto out;
    }
    qsort(r.files, r.nfiles, sizeof *r.files, by_path);
    kept = calloc(r.nfiles, sizeof *kept);
    kept_size = calloc(r.nfiles, sizeof *kept_size);
    names = calloc(r.nfiles, sizeof *names);
    from = calloc(r.nfiles, sizeof *from);
    if (!kept || !kept_size || !names || !from) {
        snprintf(err, errsz, "out of memory");
        written = LAUNCH_NOT_SAVED;
        goto out;
    }
    written = 0;
    for (size_t i = 0; i < r.nfiles; i++) {
        const RomFile *rf = &r.files[i];
        const char *src = strchr(rf->path, '/') + 1;
        const char *file = strrchr(rf->path, '/') + 1;
        if (rf->fid >= r.nfat) {
            say("skipped %s: not in the allocation table", src);
            continue;
        }
        uint32_t start = le32(r.fat + 8 * rf->fid), end = le32(r.fat + 8 * rf->fid + 4);
        uint8_t *d = end >= start ? rom_read(&r, start, end - start) : NULL;
        if (!d) {
            say("skipped %s: cannot be read", src);
            continue;
        }
        size_t n = end - start;
        unsigned w = 0, h = 0;
        char why[64];
        const char *problem = check_map(d, n, &w, &h, why, sizeof why);
        if (problem) {
            say("skipped %s: %s", src, problem);
            free(d);
            continue;
        }
        if (le16(d + 30) != w || le16(d + 32) != h) {
            d[30] = (uint8_t)w;
            d[31] = (uint8_t)(w >> 8);
            d[32] = (uint8_t)h;
            d[33] = (uint8_t)(h >> 8);
        }
        size_t twin = (size_t)written;
        for (size_t k = 0; k < (size_t)written; k++)
            if (kept_size[k] == n && !memcmp(kept[k], d, n))
                twin = k;
        if (twin < (size_t)written) {
            say("skipped %s: the same map as %s", src, from[twin]);
            free(d);
            continue;
        }
        char name[13], path[1400];
        short_name(file, names, (size_t)written, name);
        snprintf(path, sizeof path, "%s/%s", out_dir, name);
        FILE *f = fopen(path, "wb");
        if (!f || fwrite(d, 1, n, f) != n) {
            if (f)
                fclose(f);
            snprintf(err, errsz, "cannot write %s", path);
            free(d);
            written = LAUNCH_NOT_SAVED;
            goto out;
        }
        fclose(f);
        memcpy(names[written], name, sizeof name);
        snprintf(from[written], sizeof from[0], "%s", src);
        kept[written] = d;
        kept_size[written] = n;
        written++;

        uint8_t raw_title[20];
        size_t tl = 0;
        while (tl < 20 && d[10 + tl])
            raw_title[tl] = d[10 + tl], tl++;
        char map_title[64], padded[96], renamed[300] = "";
        dos_text_utf8(raw_title, tl, map_title, sizeof map_title);
        /* trailing and leading blanks, as the title is padded in the file */
        size_t ml = strlen(map_title);
        while (ml && map_title[ml - 1] == ' ')
            map_title[--ml] = 0;
        const char *shown = map_title;
        while (*shown == ' ')
            shown++;
        char upper[256];
        snprintf(upper, sizeof upper, "%s", file);
        for (char *c = upper; *c; c++)
            *c = (char)toupper((unsigned char)*c);
        if (strcmp(name, upper))
            snprintf(renamed, sizeof renamed, " (was %s)", file);
        say("%-12s %s %ux%u, %u players%s", name, pad(shown, 20, padded, sizeof padded), w, h,
            d[35], renamed);
    }
    say("%d maps in %s (cartridge %s, %s)", written, out_dir, title, code);
    import_music(&r, out_dir);
out:
    if (kept)
        for (size_t i = 0; i < r.nfiles; i++)
            free(kept[i]);
    free(kept);
    free(kept_size);
    free(names);
    free(from);
    free(r.files);
    free(r.fnt);
    free(r.fat);
    fclose(r.f);
    return written;
}

/* One map file the player chose in the launcher window: checked like the
 * DS maps and copied into dir, the copy's WORLDS, which the map chooser
 * lists under "Eigene", under a DOS name no map there has. Saved worlds
 * (.swd) and the game's own (.wld) are the same format. */
int map_import(const char *file, const char *dir, char *name, size_t namesz, char *err, size_t errsz)
{
    FILE *f = fopen(file, "rb");
    if (!f) {
        snprintf(err, errsz, "cannot open %s", file);
        return LAUNCH_NOT_MAP;
    }
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *d = n > 0 && n < (64l << 20) ? malloc((size_t)n) : NULL;
    if (!d || fread(d, 1, (size_t)n, f) != (size_t)n) {
        fclose(f);
        free(d);
        snprintf(err, errsz, "cannot read %s", file);
        return LAUNCH_NOT_MAP;
    }
    fclose(f);
    unsigned w, h;
    char why[64];
    const char *problem = check_map(d, (size_t)n, &w, &h, why, sizeof why);
    if (problem) {
        free(d);
        snprintf(err, errsz, "%s is not a map of the game: %s", file, problem);
        return LAUNCH_NOT_MAP;
    }
    SDL_CreateDirectory(dir);
    int count = 0;
    char **have = SDL_GlobDirectory(dir, "*", SDL_GLOB_CASEINSENSITIVE, &count);
    char (*names)[13] = calloc((size_t)count + 1, sizeof *names);
    int nnames = 0;
    for (int i = 0; names && i < count; i++) {
        if (strlen(have[i]) > 12)
            continue;
        for (int k = 0; have[i][k]; k++)
            names[nnames][k] = (char)toupper((unsigned char)have[i][k]);
        nnames++;
    }
    SDL_free(have);
    const char *base = strrchr(file, '/');
    const char *base2 = strrchr(file, '\\');
    if (base2 && (!base || base2 > base))
        base = base2;
    base = base ? base + 1 : file;
    char out[13];
    short_name(base, names, (size_t)nnames, out);
    free(names);
    char path[2048];
    snprintf(path, sizeof path, "%s/%s", dir, out);
    f = fopen(path, "wb");
    bool ok = f && fwrite(d, 1, (size_t)n, f) == (size_t)n;
    if (f && fclose(f))
        ok = false;
    free(d);
    if (!ok) {
        snprintf(err, errsz, "cannot write %s", path);
        return LAUNCH_NOT_SAVED;
    }
    snprintf(name, namesz, "%s", out);
    INFO("map: %s as %s (%ux%u)", file, path, w, h);
    return 0;
}
