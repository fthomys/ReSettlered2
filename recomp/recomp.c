/* Recompile S2.EXE into C sources: config, analysis, gen/. */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

#include "recomp.h"

#define FUNCS_PER_FILE 150

#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir(p, 0777)
#endif

static double now(void)
{
    struct timespec ts;
    timespec_get(&ts, TIME_UTC);
    return (double)ts.tv_sec + ts.tv_nsec / 1e9;
}

/* os.path.join for one level */
static char *path_join(const char *dir, const char *name)
{
    size_t n = strlen(dir);
    bool slash = n && (dir[n - 1] == '/' || dir[n - 1] == '\\');
    char *p = xmalloc(n + strlen(name) + 2);
    sprintf(p, slash ? "%s%s" : "%s/%s", dir, name);
    return p;
}

static void write_text(const char *dir, const char *name, const Buf *b)
{
    char *p = path_join(dir, name);
    write_if_changed(p, b->s ? b->s : "", b->len);
    free(p);
}

static void write_always(const char *dir, const char *name, const void *data, size_t n)
{
    char *p = path_join(dir, name);
    FILE *f = fopen(p, "wb");
    if (!f || fwrite(data, 1, n, f) != n)
        rc_fatal("cannot write %s", p);
    if (fclose(f))
        rc_fatal("cannot write %s", p);
    free(p);
}

static int cmp_str(const void *a, const void *b)
{
    return strcmp(*(char *const *)a, *(char *const *)b);
}

static char **list_dir(const char *dir, size_t *n)
{
    DIR *d = opendir(dir);
    if (!d)
        rc_fatal("cannot open %s", dir);
    char **names = NULL;
    size_t cnt = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, ".."))
            continue;
        names = xrealloc(names, (cnt + 1) * sizeof *names);
        names[cnt++] = xstrdup(e->d_name);
    }
    closedir(d);
    qsort(names, cnt, sizeof *names, cmp_str);
    *n = cnt;
    return names;
}

static void free_list(char **l, size_t n)
{
    for (size_t i = 0; i < n; i++)
        free(l[i]);
    free(l);
}

static const char *jstr(const Json *cfg, const char *key, const char *fallback)
{
    const Json *j = json_get(cfg, key);
    return j && j->type == J_STR ? j->str : fallback;
}

/* The config's own sha256 or one of its `sha256_variants`: files of the same
 * build that differ in a few bytes: data the code never reads, or one code
 * page whose entries stay put (docs/development.md, "Another hash for a
 * known build"). The launcher finds these by searching
 * the config's text for the digest, so it needs no change. */
static bool config_has_hash(const Json *cfg, const char *digest)
{
    if (!strcmp(jstr(cfg, "sha256", ""), digest))
        return true;
    const Json *variants = json_get(cfg, "sha256_variants");
    for (size_t i = 0; variants && i < variants->n; i++)
        if (!strcmp(jstr(variants->items[i], "sha256", ""), digest))
            return true;
    return false;
}

/* a string as is, a number in decimal */
static char *jtext(const Json *j)
{
    char buf[64];
    if (j && j->type == J_STR)
        return xstrdup(j->str);
    snprintf(buf, sizeof buf, "%lld", (long long)json_int(j));
    return xstrdup(buf);
}

/* s as a C string literal, control characters as octal escapes: a file's
 * content in the config (save_defaults) has line ends, which a C string
 * may not hold raw */
static void c_str(Buf *b, const char *s)
{
    buf_add(b, "\"");
    for (; *s; s++) {
        if ((unsigned char)*s < 0x20) {
            buf_addf(b, "\\%03o", (unsigned char)*s);
            continue;
        }
        if (*s == '\\' || *s == '"')
            buf_add(b, "\\");
        buf_addn(b, s, 1);
    }
    buf_add(b, "\"");
}

static void c_list(Buf *b, const char *name, const Json *items)
{
    buf_addf(b, "\nstatic const char *const %s[] = {", name);
    for (size_t i = 0; items && i < items->n; i++) {
        buf_add(b, "\n    ");
        c_str(b, items->items[i]->str);
        buf_add(b, ",");
    }
    buf_add(b, "\n    0,\n};");
}

/* a JSON object of strings as key, value, key, value, ... and 0 */
static void c_pairs(Buf *b, const char *name, const Json *obj)
{
    buf_addf(b, "\nstatic const char *const %s[] = {", name);
    for (size_t i = 0; obj && obj->type == J_OBJ && i < obj->n; i++) {
        buf_add(b, "\n    ");
        c_str(b, obj->keys[i]);
        buf_add(b, ", ");
        c_str(b, obj->items[i]->str);
        buf_add(b, ",");
    }
    buf_add(b, "\n    0,\n};");
}

/* A Miles real-mode driver (an .MDI file in DRIVERS) to C. Entry points come from
 * its header: the int 66h dispatcher and the two function tables after
 * the header (functions 300h-306h and 500h-506h). False for a file that
 * cannot be read or is no AIL 3 driver: the music drivers are optional,
 * the runtime plays General MIDI for a driver it has no translation of,
 * and the game has to start without them, as when the file is missing. */
static bool recompile_driver(const char *path, const char *out_dir, char *ident, size_t identsz, char **src)
{
    uint8_t *data;
    size_t size;
    if (!read_file(path, &data, &size)) {
        fprintf(stderr, "warning: cannot read %s, its music is left out\n", path);
        return false;
    }
    const char *base = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    char name[64];
    size_t nl = 0;
    for (const char *c = base; *c && *c != '.' && nl < sizeof name - 1; c++)
        if (isalnum((unsigned char)*c))
            name[nl++] = (char)tolower((unsigned char)*c);
    name[nl] = 0;
    if (size < 0x10A + 28 || (memcmp(data, "AIL3MDI", 7) && memcmp(data, "AIL3DIG", 7))) {
        fprintf(stderr, "warning: %s is not a Miles AIL 3 driver, its music is left out\n", path);
        free(data);
        return false;
    }
    uint32_t isr = (uint32_t)(data[0x34] | data[0x35] << 8);
    uint32_t seeds[15];
    size_t ns = 0;
    seeds[ns++] = isr;
    for (int i = 0; i < 14; i++) {
        uint32_t x = (uint32_t)(data[0x10A + 2 * i] | data[0x10B + 2 * i] << 8);
        if (x >= 0x130 && x < size)
            seeds[ns++] = x;
    }
    Analyzer an;
    an_init_raw(&an, data, size, true);
    an_explore_merge(&an, seeds, ns);
    char prefix[80];
    snprintf(prefix, sizeof prefix, "d_%s_", name);
    Program prog;
    prog_init(&prog, &an, NULL, 0, true, prefix);
    prog_solve(&prog, true);
    Buf b = {0};
    buf_addf(&b, "/* %s, generated by the ReSettlered II recompiler, do not edit */\n#include \"rm.h\"\n", base);
    for (size_t i = 0; i < prog.nentries; i++)
        buf_addf(&b, "\nstatic void %s%04x(void);", prefix, prog.sorted_entries[i]);
    buf_addf(&b, "\nvoid %sdispatch(uint32_t off);\n", prefix);
    int unimpl = 0;
    for (size_t i = 0; i < prog.nentries; i++) {
        char *code = prog_generate(&prog, prog.sorted_entries[i], &unimpl);
        buf_addf(&b, "\nstatic %s\n", code);
        arena_reset();
    }
    buf_addf(&b, "\nvoid %sdispatch(uint32_t off)\n{\n    switch (off & 0xFFFF) {", prefix);
    for (size_t i = 0; i < prog.nentries; i++)
        buf_addf(&b, "\n    case 0x%x: %s%04x(); return;", prog.sorted_entries[i], prefix, prog.sorted_entries[i]);
    buf_add(&b, "\n    default: rt_bad_jump(0, off); return;\n    }\n}\n");
    buf_addf(&b, "\nstatic const uint8_t %simage[%zu] = {", prefix, size);
    for (size_t k = 0; k < size; k += 24) {
        buf_add(&b, "\n    ");
        for (size_t j = k; j < k + 24 && j < size; j++)
            buf_addf(&b, j > k ? ", 0x%02x" : "0x%02x", data[j]);
        buf_add(&b, ",");
    }
    char upper[256];
    size_t ul = 0;
    for (const char *c = base; *c && ul < sizeof upper - 1; c++)
        upper[ul++] = (char)toupper((unsigned char)*c);
    upper[ul] = 0;
    buf_addf(&b, "\n};\nconst RmDriver drv_%s = { \"%s\", %simage, %zu, 0x%x, %sdispatch };\n",
             name, upper, prefix, size, isr, prefix);
    char fname[96];
    snprintf(fname, sizeof fname, "drv_%s.c", name);
    write_text(out_dir, fname, &b);
    buf_free(&b);
    printf("driver %s: %zu instructions, %zu functions, %d unsupported sites, %zu warnings\n",
           base, an.insns.n, prog.nentries, unimpl, an.nlog);
    snprintf(ident, identsz, "drv_%s", name);
    *src = path_join(out_dir, fname);
    return true;
}

void recomp_run(const char *game_dir, const char *out_dir, const char *config_dir)
{
    double t0 = now();
    size_t nd;
    char **names = list_dir(game_dir, &nd);
    char *exe = NULL;
    for (size_t i = 0; i < nd && !exe; i++) {
        char low[16];
        size_t l = strlen(names[i]);
        if (l == 6) {
            for (size_t k = 0; k <= l; k++)
                low[k] = (char)tolower((unsigned char)names[i][k]);
            if (!strcmp(low, "s2.exe"))
                exe = path_join(game_dir, names[i]);
        }
    }
    free_list(names, nd);
    if (!exe)
        rc_fatal("no S2.EXE in %s", game_dir);
    uint8_t *exe_bytes;
    size_t exe_size;
    if (!read_file(exe, &exe_bytes, &exe_size))
        rc_fatal("cannot read %s", exe);
    char digest[65];
    sha256_hex(exe_bytes, exe_size, digest);

    /* the config whose sha256 matches, in name order */
    Json *cfg = NULL;
    char *cfg_name = NULL;
    names = list_dir(config_dir, &nd);
    for (size_t i = 0; i < nd && !cfg; i++) {
        size_t l = strlen(names[i]);
        if (l < 5 || strcmp(names[i] + l - 5, ".json"))
            continue;
        char *p = path_join(config_dir, names[i]);
        uint8_t *text;
        size_t tn;
        if (!read_file(p, &text, &tn))
            rc_fatal("cannot read %s", p);
        char err[200];
        Json *j = json_parse((const char *)text, err, sizeof err);
        if (!j)
            rc_fatal("%s: %s", p, err);
        free(text);
        free(p);
        if (config_has_hash(j, digest)) {
            cfg = j;
            cfg_name = xstrdup(names[i]);
        } else {
            json_free(j);
        }
    }
    free_list(names, nd);
    if (!cfg)
        rc_fatal("S2.EXE (sha256 %s) is not a supported version; no matching config in %s", digest, config_dir);
    printf("%s: matched %s\n", exe, cfg_name);

    uint32_t delta = (uint32_t)json_int(json_get(cfg, "delta"));
    LEFile le;
    le_load(&le, exe_bytes, exe_size, delta);
    const Json *rel = json_get(cfg, "relocate");
    for (size_t i = 0; rel && i < rel->n; i++) {
        const Json *r = rel->items[i];
        const Json *split = json_get(r, "split");
        int pieces, moved;
        LEObject *obj = le_relocate_range(&le, (uint32_t)json_int(json_get(r, "start")),
                                          (uint32_t)json_int(json_get(r, "end")),
                                          (uint32_t)json_int(json_get(r, "scale")),
                                          (uint32_t)json_int(json_get(r, "new_base")),
                                          split && ((split->type == J_BOOL && split->b) || (split->type == J_NUM && split->num)),
                                          &pieces, &moved);
        char *s = jtext(json_get(r, "start")), *e = jtext(json_get(r, "end")), *sc = jtext(json_get(r, "scale"));
        printf("relocated %s-%s to 0x%x (%d pieces, %d references, x%s)\n", s, e, obj->base, pieces, moved, sc);
        free(s), free(e), free(sc);
    }
    /* Bugs of the game that DOS forgave: each entry swaps a few bytes before
     * the analysis, checked against the bytes the fix expects to replace */
    const Json *fixes = json_get(cfg, "fixes");
    for (size_t i = 0; fixes && i < fixes->n; i++) {
        const Json *fx = fixes->items[i];
        uint32_t addr = (uint32_t)json_int(json_get(fx, "addr"));
        const char *ho = jstr(fx, "old", ""), *hn = jstr(fx, "new", "");
        size_t n = strlen(ho) / 2;
        if (strlen(ho) != strlen(hn))
            rc_fatal("fix at 0x%x changes the length", addr);
        uint8_t old[64], neu[64], cur[64];
        if (n > sizeof old)
            rc_fatal("fix at 0x%x is too long", addr);
        for (size_t k = 0; k < n; k++) {
            unsigned a, b;
            sscanf(ho + 2 * k, "%2x", &a);
            sscanf(hn + 2 * k, "%2x", &b);
            old[k] = (uint8_t)a, neu[k] = (uint8_t)b;
        }
        size_t got = le_read(&le, addr, cur, n);
        if (got != n || memcmp(cur, old, n)) {
            char have[129] = "";
            for (size_t k = 0; k < got; k++)
                sprintf(have + 2 * k, "%02x", cur[k]);
            rc_fatal("fix at 0x%x expects %s, the image has %s", addr, ho, have);
        }
        LEObject *o = le_object_at(&le, addr);
        memcpy(o->data + (addr - o->base), neu, n);
    }
    U32Vec extra = {0}, noreturn = {0};
    const Json *ee = json_get(cfg, "extra_entries");
    for (size_t i = 0; ee && i < ee->n; i++)
        vec_push(&extra, (uint32_t)json_int(ee->items[i]));
    const Json *er = json_get(cfg, "extra_entry_ranges");
    for (size_t i = 0; er && i < er->n; i++) {
        uint32_t start = (uint32_t)json_int(json_get(er->items[i], "start"));
        int64_t count = json_int(json_get(er->items[i], "count"));
        uint32_t stride = (uint32_t)json_int(json_get(er->items[i], "stride"));
        for (int64_t k = 0; k < count; k++)
            vec_push(&extra, start + (uint32_t)k * stride);
    }
    const Json *nr = json_get(cfg, "noreturn");
    for (size_t i = 0; nr && i < nr->n; i++)
        vec_push(&noreturn, (uint32_t)json_int(nr->items[i]));

    Analyzer an;
    an_init_le(&an, &le);
    an_run(&an, extra.v, extra.n, noreturn.v, noreturn.n);
    printf("analysis: %zu instructions, %zu functions, %zu jump tables (%zu warnings)\n",
           an.insns.n, an.funcs.n, an.tables.n, an.nlog);

    Program prog;
    prog_init(&prog, &an, noreturn.v, noreturn.n, false, "f_");
    const Json *sj = json_get(cfg, "setjmp");
    prog.setjmp_fn = sj ? (uint32_t)json_int(sj) : 0;
    if (prog.setjmp_fn && !map_has(&prog.entries, prog.setjmp_fn))
        rc_fatal("setjmp 0x%x is not a function the analysis found", prog.setjmp_fn);
    const Json *ri = json_get(cfg, "runtime_imm");
    for (size_t i = 0; ri && i < ri->n; i++) {
        char *end;
        uint32_t a = (uint32_t)strtoul(ri->keys[i], &end, 0);
        if (!map_has(&an.insns, a))
            rc_fatal("runtime_imm address 0x%x is not a decoded instruction", a);
        map_put(&prog.runtime_imm, a, ri->items[i]->str);
    }
    prog_solve(&prog, false);

    make_dir(out_dir);
    const uint32_t *funcs = prog.sorted_entries;
    size_t nfuncs = prog.nentries;

    Buf b = {0};
    buf_add(&b, "/* generated by the ReSettlered II recompiler, do not edit */\n"
                "#include \"cpu.h\"\n"
                "\n"
                "#if defined(__TINYC__)\n"
                "#define GAME_FN(f) void f##_orig(void); void f(void);\n"
                "#define GAME_ALIAS(f) void f(void) __attribute__((weak, alias(#f \"_orig\")));\n"
                "#elif defined(__APPLE__)\n"
                "#define GAME_FN(f) void f##_orig(void) __attribute__((noinline)); \\\n"
                "    __attribute__((weak, visibility(\"hidden\"))) void f(void) { f##_orig(); }\n"
                "#define GAME_ALIAS(f)\n"
                "#else\n"
                "#define GAME_FN(f) void f##_orig(void); \\\n"
                "    void f(void) __attribute__((weak, alias(#f \"_orig\")));\n"
                "#define GAME_ALIAS(f)\n"
                "#endif\n"
                "\n");
    /* each variable once, sorted */
    char **vars = xmalloc((ri ? ri->n : 0) * sizeof *vars + 1);
    size_t nv = 0;
    for (size_t i = 0; ri && i < ri->n; i++) {
        bool dup = false;
        for (size_t k = 0; k < nv; k++)
            dup |= !strcmp(vars[k], ri->items[i]->str);
        if (!dup)
            vars[nv++] = ri->items[i]->str;
    }
    qsort(vars, nv, sizeof *vars, cmp_str);
    /* RT_DATA (cpu.h): TinyCC on Windows reaches the runtime's variables
     * only through dllimport; without it the game code read the address
     * of the import entry as the custom screen size */
    for (size_t i = 0; i < nv; i++)
        buf_addf(&b, "extern RT_DATA uint32_t %s;\n", vars[i]);
    free(vars);
    for (size_t i = 0; i < nfuncs; i++)
        buf_addf(&b, "void f_%08x(void);\n", funcs[i]);
    write_text(out_dir, "funcs.h", &b);
    buf_free(&b);

    int unimpl = 0;
    size_t nfiles = 0;
    for (size_t k = 0; k < nfuncs; k += FUNCS_PER_FILE) {
        size_t end = k + FUNCS_PER_FILE < nfuncs ? k + FUNCS_PER_FILE : nfuncs;
        buf_add(&b, "/* generated by the ReSettlered II recompiler, do not edit */\n#include \"funcs.h\"\n");
        /* before any call, so every call in this file goes through the alias */
        for (size_t i = k; i < end; i++)
            buf_addf(&b, "\nGAME_FN(f_%08x)", funcs[i]);
        buf_add(&b, "\n");
        for (size_t i = k; i < end; i++) {
            char *code = prog_generate(&prog, funcs[i], &unimpl);
            buf_add(&b, "\n");
            buf_add(&b, code);
            buf_addf(&b, "\nGAME_ALIAS(f_%08x)\n", funcs[i]);
            arena_reset();
        }
        char name[32];
        snprintf(name, sizeof name, "code_%03zu.c", nfiles);
        write_text(out_dir, name, &b);
        buf_free(&b);
        nfiles++;
    }
    /* drop stale files from a previous run with more functions */
    names = list_dir(out_dir, &nd);
    for (size_t i = 0; i < nd; i++) {
        size_t l = strlen(names[i]);
        if (!strncmp(names[i], "code_", 5) && l > 2 && !strcmp(names[i] + l - 2, ".c") &&
            strtoul(names[i] + 5, NULL, 10) >= nfiles) {
            char *p = path_join(out_dir, names[i]);
            remove(p);
            free(p);
        }
    }
    free_list(names, nd);

    buf_add(&b, "/* generated by the ReSettlered II recompiler, do not edit */\n#include \"funcs.h\"\n#include \"image.h\"\n"
                "\nconst GuestFunc guest_funcs[] = {");
    for (size_t i = 0; i < nfuncs; i++)
        buf_addf(&b, "\n    { 0x%xu, f_%08x },", funcs[i], funcs[i]);
    buf_add(&b, "\n};\n");
    write_text(out_dir, "functable.c", &b);
    buf_free(&b);

    /* relocated image: objects with fixups applied */
    Buf blob = {0};
    uint32_t (*objs)[4] = xmalloc((size_t)le.nobj * sizeof *objs);
    for (int i = 0; i < le.nobj; i++) {
        LEObject *o = &le.objects[i];
        objs[i][0] = o->base, objs[i][1] = o->vsize, objs[i][2] = (uint32_t)blob.len, objs[i][3] = o->flags;
        buf_addn(&blob, (const char *)o->data, o->vsize);
    }
    write_always(out_dir, "image.bin", blob.s, blob.len);
    buf_free(&blob);
    /* FNV-1a over the executable, for the runtime's check that the game
     * directory holds the S2.EXE the program was made from */
    uint64_t fnv = 0xcbf29ce484222325ull;
    for (size_t i = 0; i < exe_size; i++)
        fnv = (fnv ^ exe_bytes[i]) * 0x100000001b3ull;
    /* .S goes through the C preprocessor, so one file serves every object
     * format and gen/ does not depend on the system that wrote it */
    buf_add(&b, "#if defined(__APPLE__)\n"
                "    .section __TEXT,__const\n"
                "#define SYM _image_data\n"
                "#elif defined(_WIN32)\n"
                "    .section .rdata,\"dr\"\n"
                "#define SYM image_data\n"
                "#else\n"
                "    .section .rodata\n"
                "#define SYM image_data\n"
                "#endif\n"
                "    .balign 16\n"
                "    .globl SYM\n"
                "SYM:\n"
                "    .incbin \"image.bin\"\n"
                "#if defined(__ELF__)\n"
                "    .section .note.GNU-stack,\"\",@progbits\n"
                "#endif\n");
    write_text(out_dir, "imagedata.S", &b);
    buf_free(&b);

    /* Miles FM music drivers from the game's DRIVERS directory */
    char **drv_ids = NULL, **drv_srcs = NULL;
    size_t ndrv = 0;
    char *drv_dir = find_file(game_dir, "DRIVERS");
    const Json *md = json_get(cfg, "music_drivers");
    for (size_t i = 0; md && i < md->n; i++) {
        char *path = drv_dir ? find_file(drv_dir, md->items[i]->str) : NULL;
        if (!path)
            continue;
        char ident[96];
        char *src;
        if (!recompile_driver(path, out_dir, ident, sizeof ident, &src)) {
            free(path);
            continue;
        }
        drv_ids = xrealloc(drv_ids, (ndrv + 1) * sizeof *drv_ids);
        drv_srcs = xrealloc(drv_srcs, (ndrv + 2) * sizeof *drv_srcs);
        drv_ids[ndrv] = xstrdup(ident);
        drv_srcs[ndrv] = src;
        ndrv++;
        free(path);
    }
    free(drv_dir);
    names = list_dir(out_dir, &nd);
    for (size_t i = 0; i < nd; i++) {
        size_t l = strlen(names[i]);
        if (strncmp(names[i], "drv_", 4) || l < 2 || strcmp(names[i] + l - 2, ".c"))
            continue;
        char *p = path_join(out_dir, names[i]);
        bool keep = false;
        for (size_t k = 0; k < ndrv; k++)
            keep |= !strcmp(drv_srcs[k], p);
        if (!keep)
            remove(p);
        free(p);
    }
    free_list(names, nd);
    buf_add(&b, "/* generated by the ReSettlered II recompiler, do not edit */\n#include \"rm.h\"\n");
    for (size_t i = 0; i < ndrv; i++)
        buf_addf(&b, "\nextern const RmDriver %s;", drv_ids[i]);
    buf_add(&b, "\nconst RmDriver *const rm_drivers[] = {");
    for (size_t i = 0; i < ndrv; i++)
        buf_addf(&b, "\n    &%s,", drv_ids[i]);
    buf_add(&b, "\n    0,\n};\n");
    write_text(out_dir, "drivers.c", &b);
    buf_free(&b);
    drv_srcs = xrealloc(drv_srcs, (ndrv + 1) * sizeof *drv_srcs);
    drv_srcs[ndrv] = path_join(out_dir, "drivers.c");

    /* Everything the runtime needs from gen/, in one structure
     * (runtime/module.h), linked in or taken from TinyCC's module. */
    const Json *ud = json_get(cfg, "user_data");
    const Json *mxy = json_get(cfg, "mouse_xy");
    uint32_t mouse_xy = mxy ? (uint32_t)json_int(mxy) : 0;
    buf_add(&b, "/* generated by the ReSettlered II recompiler, do not edit */\n#include \"module.h\"\n"
                "\nstatic const ImageObject objects[] = {");
    for (int i = 0; i < le.nobj; i++)
        buf_addf(&b, "\n    { 0x%xu, 0x%xu, 0x%xu, 0x%xu },", objs[i][0], objs[i][1], objs[i][2], objs[i][3]);
    buf_add(&b, "\n};");
    c_list(&b, "save_from", json_get(ud, "save_from"));
    c_list(&b, "user_files", json_get(ud, "files"));
    c_pairs(&b, "save_defaults", json_get(ud, "save_defaults"));
    /* where the game's longjmp may land: behind each call to setjmp */
    size_t nresume = 0;
    buf_add(&b, "\n\nstatic const uint32_t resume_points[] = {");
    uint32_t *all = map_sorted_keys(&an.insns, &(size_t){0});
    for (size_t i = 0, n = an.insns.n; prog.setjmp_fn && i < n; i++) {
        const Insn *ins = map_get(&an.insns, all[i]);
        if (!strcmp(ins->mn, "call") && ins->ops[0].kind == OP_IMM && ins->ops[0].imm == prog.setjmp_fn) {
            buf_addf(&b, " 0x%xu,", INSN_END(ins));
            nresume++;
        }
    }
    free(all);
    buf_add(&b, " 0 };");
    buf_addf(&b, "\n\nconst GameModule game_module = {"
                 "\n    .sha256 = \"%s\","
                 "\n    .exe_fnv = 0x%llxull,"
                 "\n    .entry = 0x%xu,"
                 "\n    .esp = 0x%xu,"
                 "\n    .objects = objects,"
                 "\n    .object_count = %d,"
                 "\n#ifndef S2R_IMAGE_FILE"
                 "\n    .data = image_data,"
                 "\n#endif"
                 "\n    .mouse_xy = 0x%xu,"
                 "\n    .user_dir = ",
             digest, (unsigned long long)fnv, le_entry(&le), le_initial_esp(&le), le.nobj, mouse_xy);
    c_str(&b, jstr(ud, "dir", ""));
    buf_add(&b, ",\n    .save_dir = ");
    c_str(&b, jstr(ud, "save", ""));
    buf_addf(&b, ","
                 "\n    .save_from = save_from,"
                 "\n    .user_files = user_files,"
                 "\n    .save_defaults = save_defaults,"
                 "\n    .funcs = guest_funcs,"
                 "\n    .func_count = %zu,"
                 "\n    .drivers = rm_drivers,"
                 "\n    .driver_count = %zu,"
                 "\n    .resume = resume_points,"
                 "\n    .resume_count = %zu,"
                 "\n};\n",
             nfuncs, ndrv, nresume);
    write_text(out_dir, "image.c", &b);
    buf_free(&b);
    free(objs);

    /* make matches these against $(GEN)/%.c, so '/' on Windows too */
    buf_add(&b, "# generated by the ReSettlered II recompiler\nGEN_SRCS :=");
    for (size_t i = 0; i < nfiles; i++) {
        char name[32];
        snprintf(name, sizeof name, "code_%03zu.c", i);
        char *p = path_join(out_dir, name);
        buf_addf(&b, " %s", p);
        free(p);
    }
    for (size_t i = 0; i <= ndrv; i++)
        buf_addf(&b, " %s", drv_srcs[i]);
    char *ft = path_join(out_dir, "functable.c"), *ic = path_join(out_dir, "image.c");
    char *as = path_join(out_dir, "imagedata.S");
    buf_addf(&b, " %s %s\nGEN_ASM := %s\n", ft, ic, as);
    free(ft), free(ic), free(as);
    /* fixes for this executable, written against runtime/mod.h, and the
     * version's address table for them (patches/s2/<version>/addr.h) */
#ifdef _WIN32
    for (char *c = b.s; *c; c++)
        if (*c == '\\')
            *c = '/';
#endif
    /* The same sources by name alone, for the TinyCC build: it translates
     * into the player's data folder, whose path may hold spaces
     * ("C:/Users/Max Mustermann/..."), and GEN_SRCS cannot be split there. */
    buf_add(&b, "GEN_FILES :=");
    for (size_t i = 0; i < nfiles; i++)
        buf_addf(&b, " code_%03zu.c", i);
    for (size_t i = 0; i <= ndrv; i++) {
        const char *slash = strrchr(drv_srcs[i], '/'), *back = strrchr(drv_srcs[i], '\\');
        const char *name = back && (!slash || back > slash) ? back + 1 : slash ? slash + 1 : drv_srcs[i];
        buf_addf(&b, " %s", name);
    }
    buf_add(&b, " functable.c image.c\n");
    buf_addf(&b, "PATCH_DIR := %s\nPATCH_ADDR := %s\n", jstr(cfg, "patches", ""), jstr(cfg, "patch_addresses", ""));
    write_always(out_dir, "files.mk", b.s, b.len);
    buf_free(&b);

    for (size_t i = 0; i < an.nlog; i++)
        buf_addf(&b, i ? "\n%s" : "%s", an.log[i]);
    buf_add(&b, "\n");
    size_t nrej;
    uint32_t *rej = map_sorted_keys(&an.rejected, &nrej);
    for (size_t i = 0; i < nrej; i++)
        buf_addf(&b, "rejected candidate 0x%x: %s\n", rej[i], (const char *)map_get(&an.rejected, rej[i]));
    free(rej);
    write_always(out_dir, "analysis.log", b.s, b.len);
    buf_free(&b);

    printf("wrote %zu C files, %zu functions, %d unsupported instruction sites, %.1fs\n",
           nfiles, nfuncs, unimpl, now() - t0);
    for (size_t i = 0; i < ndrv; i++)
        free(drv_ids[i]);
    for (size_t i = 0; i <= ndrv; i++)
        free(drv_srcs[i]);
    free(drv_ids);
    free(drv_srcs);
}
