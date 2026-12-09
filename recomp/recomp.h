/* The recompiler: S2.EXE and the Miles drivers to C (docs/launcher.md).
 * It started as a port of a Python recompiler and wrote the same gen/ byte
 * for byte for all three supported versions before that was removed. A
 * few quirks of the Python version are kept on purpose: every build was
 * tested with the code they produce. */
#ifndef S2R_RECOMP_H
#define S2R_RECOMP_H

#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* ---- util.c ---- */

/* Errors end the recompile. The launcher sets a handler that returns to
 * it instead of exiting; it must not return. */
extern void (*rc_fatal_handler)(const char *msg);
/* MinGW's gcc checks "printf" formats against the old msvcrt, which knew
 * no %zu; these functions format through UCRT's vsnprintf, which does */
#if defined(__MINGW32__) && !defined(__clang__)
#define PRINTF_LIKE(f, a) __attribute__((format(gnu_printf, f, a)))
#else
#define PRINTF_LIKE(f, a) __attribute__((format(printf, f, a)))
#endif

_Noreturn void rc_fatal(const char *fmt, ...) PRINTF_LIKE(1, 2);
void *xmalloc(size_t n);
void *xcalloc(size_t n, size_t m);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);

/* Strings of one generated function; freed together by arena_reset(). */
char *af(const char *fmt, ...) PRINTF_LIKE(1, 2);
char *avf(const char *fmt, va_list ap);
char *astrdup(const char *s);
void arena_reset(void);

typedef struct {
    char *s;
    size_t len, cap;
} Buf;
void buf_add(Buf *b, const char *s);
void buf_addn(Buf *b, const char *s, size_t n);
void buf_addf(Buf *b, const char *fmt, ...) PRINTF_LIKE(2, 3);
void buf_free(Buf *b);

typedef struct {
    uint32_t *v;
    size_t n, cap;
} U32Vec;
void vec_push(U32Vec *v, uint32_t x);
bool vec_has(const U32Vec *v, uint32_t x);

/* uint32 -> pointer, open addressing; a set stores (void *)1 */
typedef struct {
    uint32_t *keys;
    void **vals;
    uint8_t *state;             /* 0 free, 1 used, 2 deleted */
    size_t cap, n, used;
} Map;
void *map_get(const Map *m, uint32_t k);
bool map_has(const Map *m, uint32_t k);
void map_put(Map *m, uint32_t k, void *v);
void map_del(Map *m, uint32_t k);
void map_clear(Map *m);
void map_free(Map *m);
/* keys in ascending order; the caller frees the array */
uint32_t *map_sorted_keys(const Map *m, size_t *n);
/* qsort's comparison for uint32_t */
int cmp_u32(const void *a, const void *b);
/* the index of x in the ascending v[0..n), or -1 */
long find_u32(const uint32_t *v, size_t n, uint32_t x);
/* whether s is one of the NULL-terminated list */
bool str_in(const char *s, const char *const *list);
#define SET_ADD(m, k) map_put((m), (k), (void *)1)

/* a new copy of s with every old replaced by rep */
char *astr_replace(const char *s, const char *old, const char *rep);
/* list of strings joined with sep */
char *ajoin(char **parts, size_t n, const char *sep);

bool read_file(const char *path, uint8_t **data, size_t *size);
/* Write only when the contents differ, so make rebuilds only what changed. */
bool write_if_changed(const char *path, const char *text, size_t len);
/* The entry of dir whose name matches case-insensitively, or NULL. */
char *find_file(const char *dir, const char *name);

/* ---- sha256.c ---- */
void sha256_hex(const uint8_t *data, size_t n, char out[65]);

/* ---- json.c ---- */
typedef enum { J_NULL, J_BOOL, J_NUM, J_STR, J_ARR, J_OBJ } JType;
typedef struct Json {
    JType type;
    double num;
    bool b;
    char *str;
    struct Json **items;        /* array elements or object values */
    char **keys;                /* object keys, in file order */
    size_t n;
} Json;
Json *json_parse(const char *text, char *err, size_t errsz);
const Json *json_get(const Json *obj, const char *key);
void json_free(Json *j);
/* a number, or a string with one in C notation (0x for hex) */
int64_t json_int(const Json *j);

/* ---- le.c ---- */
typedef struct {
    int index;                  /* 1-based */
    uint32_t vsize, base, flags;
    uint32_t page_index, page_count;
    uint8_t *data;
} LEObject;

typedef struct {
    uint32_t src;
    int kind;
    uint32_t target;
} Fixup;

typedef struct {
    const uint8_t *raw;
    size_t raw_size;
    uint32_t num_pages, eip_obj, eip_off, esp_obj, esp_off;
    uint32_t page_size, last_page_size;
    LEObject *objects;
    int nobj;
    Fixup *fixups;
    size_t nfix;
} LEFile;

void le_load(LEFile *le, const uint8_t *raw, size_t size, uint32_t delta);
LEObject *le_object_at(LEFile *le, uint32_t addr);
/* le.read: copies up to n bytes, returns how many the object holds */
size_t le_read(LEFile *le, uint32_t addr, uint8_t *out, size_t n);
LEObject *le_relocate_range(LEFile *le, uint32_t lo, uint32_t hi, uint32_t scale,
                            uint32_t new_base, bool split, int *pieces, int *moved);
uint32_t le_entry(const LEFile *le);
uint32_t le_initial_esp(const LEFile *le);

/* ---- an.c ---- */
enum { OP_REG, OP_IMM, OP_MEM, OP_OTHER };

typedef struct {
    int kind;
    int size;
    const char *reg;            /* OP_REG */
    uint32_t imm;               /* OP_IMM */
    const char *seg, *base, *index;   /* OP_MEM, NULL when absent */
    int scale;
    uint32_t disp;
} Operand;

enum { REP_NONE, REP_REP, REP_REPNE };

typedef struct {
    uint32_t addr;
    int size;
    char mn[32];
    int rep;
    int nops;
    Operand ops[8];
    uint8_t raw[16];
    char *text;
    bool op16, ad16;
    const char *segovr;
} Insn;

#define INSN_END(i) ((i)->addr + (uint32_t)(i)->size)

typedef struct {
    uint32_t *targets;
    size_t n;
} Table;

typedef struct {
    bool raw;                   /* a driver file: no objects, no fixups */
    const uint8_t *data;        /* raw */
    size_t data_size;
    LEObject **objs;            /* sorted by base */
    int nobjs;
    Map fixup_at;               /* src -> Fixup * */
    Map table_bytes;
} Image;

typedef struct {
    Image img;
    LEFile *le;
    bool mode16;
    size_t md;                  /* capstone handle */
    Map insns, funcs, tables, call_tables, decode_cache, rejected, noreturn;
    char **log;
    size_t nlog, caplog;
} Analyzer;

void an_init_le(Analyzer *an, LEFile *le);
void an_init_raw(Analyzer *an, const uint8_t *data, size_t size, bool mode16);
void an_run(Analyzer *an, const uint32_t *extra, size_t nextra, const uint32_t *noreturn, size_t nnoreturn);
/* decodes what the seeds reach, without guessing at code elsewhere, and
 * adds it; for the drivers */
void an_explore_merge(Analyzer *an, const uint32_t *seeds, size_t n);
void an_log(Analyzer *an, const char *fmt, ...) PRINTF_LIKE(2, 3);
bool is_jcc(const char *mn);
bool is_loop(const char *mn);
bool img_is_code(const Image *img, uint32_t a);

/* ---- codegen.c ---- */
typedef struct Body Body;

typedef struct {
    Analyzer *an;
    bool mode16;
    const char *prefix;
    Map runtime_imm;            /* insn addr -> C variable name */
    Map *insns;
    Map entries;
    uint32_t *sorted_entries;
    size_t nentries;
    Map noreturn;
    Map *tables;
    Map bodies;
    uint32_t setjmp_fn;         /* the game's setjmp, 0 if none (config "setjmp") */
} Program;

void prog_init(Program *p, Analyzer *an, const uint32_t *noreturn, size_t nnoreturn, bool mode16,
               const char *prefix);
void prog_solve(Program *p, bool quiet);
/* the C of one function; arena strings */
char *prog_generate(Program *p, uint32_t entry, int *unimpl);

/* ---- recomp.c ---- */
/* game_dir/S2.EXE into out_dir with the configs in config_dir; messages
 * go to stdout */
void recomp_run(const char *game_dir, const char *out_dir, const char *config_dir);

#endif
