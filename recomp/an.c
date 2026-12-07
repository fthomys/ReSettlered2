/* x86-32 decoding and control-flow analysis: which
 * instructions are reachable code, where functions start, jump tables. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <capstone/capstone.h>

#include "recomp.h"

static const char *const JCC[] = {"jo", "jno", "jb", "jae", "je", "jne", "jbe", "ja", "js", "jns",
                                  "jp", "jnp", "jl", "jge", "jle", "jg", NULL};
static const char *const LOOPS[] = {"loop", "loope", "loopne", "jecxz", "jcxz", NULL};
/* Instructions that practically never appear in this game's real code.
 * Hitting one while validating a speculative entry point means data. */
static const char *const JUNK[] = {"arpl", "bound", "into", "insb", "insw", "insd", "outsb", "outsw",
                                   "outsd", "clts", "salc", "int1", "icebp", "ud2", "fisttp", "femms",
                                   "por", "sldt", "sidt", "aaa", "aas", "daa", "das", "xlatb", "hlt",
                                   "cmc", "lds", "verr", "lar", "lsl", "enter_bad", NULL};
static const uint32_t PLAUSIBLE_INTS[] = {0x03, 0x10, 0x15, 0x16, 0x1a, 0x21, 0x2f, 0x31, 0x33, 0x386};

static bool in_list(const char *const *list, const char *s)
{
    for (; *list; list++)
        if (!strcmp(*list, s))
            return true;
    return false;
}

bool is_jcc(const char *mn) { return in_list(JCC, mn); }
bool is_loop(const char *mn) { return in_list(LOOPS, mn); }

static Insn none_insn;          /* decode cache entry for "not decodable" */
#define NONE_INSN (&none_insn)

void an_log(Analyzer *an, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (an->nlog == an->caplog) {
        an->caplog = an->caplog ? an->caplog * 2 : 64;
        an->log = xrealloc(an->log, an->caplog * sizeof *an->log);
    }
    an->log[an->nlog++] = xstrdup(buf);
}

/* ---- image ---- */

static LEObject *img_obj(const Image *img, uint32_t a)
{
    for (int i = 0; i < img->nobjs; i++) {
        LEObject *o = img->objs[i];
        if (o->base <= a && (uint64_t)a < (uint64_t)o->base + o->vsize)
            return o;
    }
    return NULL;
}

bool img_is_code(const Image *img, uint32_t a)
{
    if (img->raw)
        return a < img->data_size;
    for (int i = 0; i < img->nobjs; i++) {
        LEObject *o = img->objs[i];
        if ((o->flags & 4) && o->base <= a && (uint64_t)a < (uint64_t)o->base + o->vsize)
            return true;
    }
    return false;
}

/* bytes_at: up to n bytes, fewer at an object's end */
static size_t img_bytes(const Image *img, uint32_t a, uint8_t *out, size_t n)
{
    if (img->raw) {
        if (a >= img->data_size)
            return 0;
        if (n > img->data_size - a)
            n = img->data_size - a;
        memcpy(out, img->data + a, n);
        return n;
    }
    LEObject *o = img_obj(img, a);
    if (!o)
        return 0;
    uint32_t off = a - o->base;
    if (n > o->vsize - off)
        n = o->vsize - off;
    memcpy(out, o->data + off, n);
    return n;
}

static bool img_u32(const Image *img, uint32_t a, uint32_t *v)
{
    uint8_t b[4];
    if (img_bytes(img, a, b, 4) != 4)
        return false;
    *v = (uint32_t)b[0] | (uint32_t)b[1] << 8 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 24;
    return true;
}

/* bytes a fixup patches, by its LE source type */
static int fixup_len(const Fixup *f)
{
    switch (f->kind) {
    case 0:
        return 1;
    case 2:     /* 16-bit selector */
    case 5:     /* 16-bit offset */
        return 2;
    case 6:     /* 16:32 pointer */
        return 6;
    default:
        return 4;
    }
}

/* a fixup not fully inside [a, e) but overlapping it; the longest one
 * (6 bytes) can start 5 bytes before a and still reach into it */
static bool img_straddles(const Image *img, uint32_t a, uint32_t e)
{
    if (img->raw)
        return false;
    for (uint32_t s = a >= 5 ? a - 5 : 0; s < e; s++) {
        const Fixup *f = map_get(&img->fixup_at, s);
        if (!f)
            continue;
        uint64_t end = (uint64_t)s + (uint32_t)fixup_len(f);
        if (end > a && (s < a || end > e))
            return true;
    }
    return false;
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static void image_init(Image *img, LEFile *le)
{
    memset(img, 0, sizeof *img);
    img->le = le;
    img->nobjs = le->nobj;
    img->objs = xmalloc((size_t)le->nobj * sizeof *img->objs);
    for (int i = 0; i < le->nobj; i++) {
        /* stable insertion by base, like Python's sorted */
        int j = i;
        while (j > 0 && img->objs[j - 1]->base > le->objects[i].base) {
            img->objs[j] = img->objs[j - 1];
            j--;
        }
        img->objs[j] = &le->objects[i];
    }
    for (size_t i = 0; i < le->nfix; i++)
        map_put(&img->fixup_at, le->fixups[i].src, &le->fixups[i]);
    /* runs of >= 3 consecutive dword fixups pointing into code are tables */
    size_t n = 0, k = 0;
    uint32_t *srcs = xmalloc((img->fixup_at.n + 1) * sizeof *srcs);
    for (size_t i = 0; i < img->fixup_at.cap; i++) {
        if (img->fixup_at.state[i] != 1)
            continue;
        const Fixup *f = img->fixup_at.vals[i];
        if (f->kind == 7 && img_is_code(img, img->fixup_at.keys[i]) && img_is_code(img, f->target))
            srcs[n++] = img->fixup_at.keys[i];
    }
    qsort(srcs, n, sizeof *srcs, cmp_u32);
    while (k < n) {
        size_t j = k;
        while (j + 1 < n && srcs[j + 1] == srcs[j] + 4)
            j++;
        if (j - k + 1 >= 3)
            for (uint32_t a = srcs[k]; a < srcs[j] + 4; a++)
                SET_ADD(&img->table_bytes, a);
        k = j + 1;
    }
    free(srcs);
}

/* ---- decoding ---- */

static const char *seg_name(x86_reg r)
{
    switch (r) {
    case X86_REG_ES: return "es";
    case X86_REG_CS: return "cs";
    case X86_REG_SS: return "ss";
    case X86_REG_DS: return "ds";
    case X86_REG_FS: return "fs";
    case X86_REG_GS: return "gs";
    default: return NULL;
    }
}

static const char *prefix_seg(uint8_t p)
{
    switch (p) {
    case 0x26: return "es";
    case 0x2e: return "cs";
    case 0x36: return "ss";
    case 0x3e: return "ds";
    case 0x64: return "fs";
    case 0x65: return "gs";
    default: return NULL;
    }
}

static Insn *make_insn(Analyzer *an, const cs_insn *ci)
{
    const cs_x86 *x = &ci->detail->x86;
    Insn *ins = xcalloc(1, sizeof *ins);
    ins->addr = (uint32_t)ci->address;
    ins->size = ci->size;
    /* the mnemonic's last word; rep/lock prefixes before it */
    char words[8][32];
    int nw = 0;
    for (const char *p = ci->mnemonic; *p && nw < 8;) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!*p)
            break;
        int l = 0;
        while (*p && *p != ' ' && *p != '\t' && l < 31)
            words[nw][l++] = *p++;
        words[nw++][l] = 0;
    }
    for (int i = 0; i + 1 < nw; i++) {
        if (!strcmp(words[i], "rep") || !strcmp(words[i], "repe") || !strcmp(words[i], "repz"))
            ins->rep = REP_REP;
        else if (!strcmp(words[i], "repne") || !strcmp(words[i], "repnz"))
            ins->rep = REP_REPNE;
        else if (!strcmp(words[i], "lock"))
            ins->lock = true;
    }
    strcpy(ins->mn, nw ? words[nw - 1] : "");
    memcpy(ins->raw, ci->bytes, ci->size < 16 ? ci->size : 16);
    /* f'{mnemonic} {op_str}'.strip() */
    char text[256];
    snprintf(text, sizeof text, "%s %s", ci->mnemonic, ci->op_str);
    char *s = text, *e = text + strlen(text);
    while (*s == ' ' || *s == '\t' || *s == '\n')
        s++;
    while (e > s && (e[-1] == ' ' || e[-1] == '\t' || e[-1] == '\n'))
        *--e = 0;
    ins->text = xstrdup(s);
    /* effective sizes: the 66h/67h prefixes toggle the mode's default */
    ins->op16 = (x->prefix[2] == 0x66) != an->mode16;
    ins->ad16 = (x->prefix[3] == 0x67) != an->mode16;
    ins->segovr = prefix_seg(x->prefix[1]);
    ins->nops = x->op_count < 8 ? x->op_count : 8;
    for (int i = 0; i < ins->nops; i++) {
        const cs_x86_op *op = &x->operands[i];
        Operand *o = &ins->ops[i];
        o->size = op->size;
        if (op->type == X86_OP_REG) {
            o->kind = OP_REG;
            o->reg = cs_reg_name(an->md, op->reg);
        } else if (op->type == X86_OP_IMM) {
            o->kind = OP_IMM;
            o->imm = (uint32_t)op->imm;
        } else if (op->type == X86_OP_MEM) {
            o->kind = OP_MEM;
            o->seg = seg_name(op->mem.segment);
            o->base = op->mem.base ? cs_reg_name(an->md, op->mem.base) : NULL;
            o->index = op->mem.index ? cs_reg_name(an->md, op->mem.index) : NULL;
            o->scale = op->mem.scale;
            o->disp = (uint32_t)op->mem.disp;
        } else {
            o->kind = OP_OTHER;
        }
    }
    return ins;
}

static Insn *decode(Analyzer *an, uint32_t a)
{
    Insn *c = map_get(&an->decode_cache, a);
    if (c)
        return c == NONE_INSN ? NULL : c;
    Insn *r = NULL;
    if (img_is_code(&an->img, a)) {
        uint8_t b[16];
        size_t n = img_bytes(&an->img, a, b, 16);
        cs_insn *ci;
        if (n && cs_disasm(an->md, b, n, a, 1, &ci) == 1) {
            r = make_insn(an, ci);
            cs_free(ci, 1);
        }
    }
    map_put(&an->decode_cache, a, r ? r : NONE_INSN);
    return r;
}

static const char *reg32(const char *r)
{
    static const char *const m[][2] = {
        {"al", "eax"}, {"ah", "eax"}, {"ax", "eax"}, {"bl", "ebx"}, {"bh", "ebx"}, {"bx", "ebx"},
        {"cl", "ecx"}, {"ch", "ecx"}, {"cx", "ecx"}, {"dl", "edx"}, {"dh", "edx"}, {"dx", "edx"},
        {"si", "esi"}, {"di", "edi"}, {"bp", "ebp"}, {"sp", "esp"}};
    for (size_t i = 0; i < sizeof m / sizeof m[0]; i++)
        if (!strcmp(m[i][0], r))
            return m[i][1];
    return r;
}

static void an_common_init(Analyzer *an, bool mode16)
{
    an->mode16 = mode16;
    csh h;
    if (cs_open(CS_ARCH_X86, mode16 ? CS_MODE_16 : CS_MODE_32, &h) != CS_ERR_OK)
        rc_fatal("cannot start capstone");
    cs_option(h, CS_OPT_DETAIL, CS_OPT_ON);
    an->md = h;
}

void an_init_le(Analyzer *an, LEFile *le)
{
    memset(an, 0, sizeof *an);
    an->le = le;
    image_init(&an->img, le);
    an_common_init(an, false);
}

void an_init_raw(Analyzer *an, const uint8_t *data, size_t size, bool mode16)
{
    memset(an, 0, sizeof *an);
    an->img.raw = true;
    an->img.data = data;
    an->img.data_size = size;
    an_common_init(an, mode16);
}

/* ---- exploration ---- */

typedef struct {
    bool ok;
    char reason[320];
    Map new_insns, nfuncs, ntables, ncall;
} Explore;

static Insn *known(const Analyzer *an, const Explore *x, uint32_t a)
{
    Insn *i = map_get(&x->new_insns, a);
    return i ? i : map_get(&an->insns, a);
}

static bool in_tables(const Map *tables, uint32_t a)
{
    for (size_t i = 0; i < tables->cap; i++) {
        if (tables->state[i] != 1)
            continue;
        const Table *t = tables->vals[i];
        uint32_t k = tables->keys[i];
        if (k <= a && (uint64_t)a < (uint64_t)k + 4 * t->n)
            return true;
    }
    return false;
}

static bool in_data(const Analyzer *an, uint32_t a, const Map *extra)
{
    if (map_has(&an->img.table_bytes, a))
        return true;
    if (in_tables(&an->tables, a) || in_tables(&an->call_tables, a))
        return true;
    return extra && in_tables(extra, a);
}

static bool has_fixup_in(const Analyzer *an, const Insn *ins)
{
    for (int k = 0; k < ins->size; k++)
        if (map_has(&an->img.fixup_at, ins->addr + (uint32_t)k))
            return true;
    return false;
}

/* absolute memory operand outside low memory without a relocation */
static bool bad_abs(const Analyzer *an, const Insn *ins)
{
    for (int i = 0; i < ins->nops; i++) {
        const Operand *o = &ins->ops[i];
        if (o->kind == OP_MEM && !o->base && !o->index && o->disp >= 0x110000 && !has_fixup_in(an, ins))
            return true;
    }
    return false;
}

static bool looks_junk(const Insn *ins)
{
    if (in_list(JUNK, ins->mn))
        return true;
    if (ins->mn[0] == '.' || !strcmp(ins->mn, "(bad)"))
        return true;
    if (ins->ad16)
        return true;
    if (!strcmp(ins->mn, "int") && ins->nops) {
        if (ins->ops[0].kind != OP_IMM)
            return true;
        for (size_t i = 0; i < sizeof PLAUSIBLE_INTS / sizeof PLAUSIBLE_INTS[0]; i++)
            if (ins->ops[0].imm == PLAUSIBLE_INTS[i])
                return false;
        return true;
    }
    return false;
}

static bool overlaps(const Analyzer *an, const Explore *x, const Insn *ins)
{
    for (uint32_t k = 1; k < 16; k++) {
        Insn *p = known(an, x, ins->addr - k);
        if (p && INSN_END(p) > ins->addr)
            return true;
    }
    for (int k = 1; k < ins->size; k++)
        if (map_has(&x->new_insns, ins->addr + (uint32_t)k) || map_has(&an->insns, ins->addr + (uint32_t)k))
            return true;
    return false;
}

static bool branch_target(const Insn *ins, uint32_t *t)
{
    if (ins->nops && ins->ops[0].kind == OP_IMM) {
        *t = ins->ops[0].imm;
        return true;
    }
    return false;
}

/* previous instructions, scanning back over known ones */
static int prev_insns(const Analyzer *an, const Explore *x, uint32_t a, int count, Insn **res)
{
    int n = 0;
    uint32_t cur = a;
    for (int c = 0; c < count; c++) {
        Insn *found = NULL;
        for (uint32_t k = 1; k < 16; k++) {
            Insn *p = known(an, x, cur - k);
            if (p && INSN_END(p) == cur) {
                found = p;
                break;
            }
        }
        if (!found)
            break;
        res[n++] = found;
        cur = found->addr;
    }
    return n;
}

/* jmp/call [reg*4 + table] or [reg + table]: entries are consecutive
 * dword relocations into code. The Python version also meant to stop at
 * entries the current exploration already knew, but tested an empty dict,
 * so that check never applied and is left out here. */
static Table *find_table(Analyzer *an, const Explore *x, const Insn *ins, uint32_t *tbl_out)
{
    if (!ins->nops || ins->ops[0].kind != OP_MEM)
        return NULL;
    const Operand *op = &ins->ops[0];
    const char *regs[2];
    int nregs = 0;
    if (op->base)
        regs[nregs++] = op->base;
    if (op->index)
        regs[nregs++] = op->index;
    if (nregs != 1)
        return NULL;
    uint32_t tbl = op->disp;
    if (!img_is_code(&an->img, tbl) && (an->img.raw || !img_obj(&an->img, tbl)))
        return NULL;
    const Fixup *fx = map_get(&an->img.fixup_at, tbl);
    if (!fx || fx->kind != 7 || !img_is_code(&an->img, fx->target))
        return NULL;
    const char *idx = regs[0];
    bool have_bound = false;
    int64_t bound = 0;
    if (op->index && op->scale == 4) {
        Insn *prev[6];
        int np = prev_insns(an, x, ins->addr, 6, prev);
        for (int i = 0; i < np; i++) {
            Insn *p = prev[i];
            if (!strcmp(p->mn, "cmp") && p->ops[0].kind == OP_REG && p->ops[1].kind == OP_IMM &&
                !strcmp(reg32(p->ops[0].reg), reg32(idx))) {
                have_bound = true;
                bound = p->ops[1].imm;
                Insn *nxt = known(an, x, INSN_END(p));
                if (!nxt)
                    nxt = decode(an, INSN_END(p));
                if (nxt && !strcmp(nxt->mn, "jae"))
                    bound -= 1;
                break;
            }
        }
    }
    /* Call tables may contain null slots (unused formats, AIL's mixer
     * table), so zeros are skipped; the table ends before the first slot
     * that is neither, and trailing zeros do not belong to it. */
    U32Vec targets = {0};
    U32Vec nulls = {0};         /* positions holding None */
    int64_t last = -1;
    for (int64_t n = 0; n < 4096; n++) {
        uint32_t ea = tbl + (uint32_t)(4 * n);
        if (have_bound && n > bound)
            break;
        if (n > 0 && (map_has(&an->insns, ea) || map_has(&an->tables, ea) || map_has(&an->call_tables, ea)))
            break;
        fx = map_get(&an->img.fixup_at, ea);
        uint32_t v;
        if (fx && fx->kind == 7 && img_is_code(&an->img, fx->target)) {
            vec_push(&targets, fx->target);
            last = n;
        } else if (!fx && img_u32(&an->img, ea, &v) && v == 0 && !have_bound && !strcmp(ins->mn, "call")) {
            vec_push(&nulls, (uint32_t)targets.n);
            vec_push(&targets, 0);
        } else {
            break;
        }
    }
    targets.n = (size_t)(last + 1);
    Table *t = xcalloc(1, sizeof *t);
    t->targets = xmalloc((targets.n + 1) * sizeof *t->targets);
    for (size_t i = 0; i < targets.n; i++) {
        bool is_null = false;
        for (size_t k = 0; k < nulls.n; k++)
            if (nulls.v[k] == i)
                is_null = true;
        if (!is_null)
            t->targets[t->n++] = targets.v[i];
    }
    free(targets.v);
    free(nulls.v);
    if (!t->n) {
        free(t->targets);
        free(t);
        return NULL;
    }
    *tbl_out = tbl;
    return t;
}

static void explore_free(Explore *x)
{
    map_free(&x->new_insns);
    map_free(&x->nfuncs);
    map_free(&x->ntables);
    map_free(&x->ncall);
}

#define FAIL(...) do { snprintf(x->reason, sizeof x->reason, __VA_ARGS__); x->ok = false; \
    free(stack.v); map_free(&seen); return; } while (0)

/* Recursive descent from seeds. speculative: fail instead of warning on
 * anything that is not code; strict: also fail on rare instructions. */
static void explore(Analyzer *an, const uint32_t *seeds, size_t nseeds, bool speculative, bool strict, Explore *x)
{
    memset(x, 0, sizeof *x);
    x->ok = true;
    U32Vec stack = {0};
    Map seen = {0};
    for (size_t i = 0; i < nseeds; i++) {
        vec_push(&stack, seeds[i]);
        SET_ADD(&x->nfuncs, seeds[i]);
    }
    while (stack.n) {
        uint32_t a = stack.v[--stack.n];
        for (;;) {
            if (map_has(&seen, a) || map_has(&an->insns, a))
                break;
            if (map_has(&an->img.table_bytes, a) || in_data(an, a, &x->ntables)) {
                if (speculative)
                    FAIL("runs into data at 0x%x", a);
                an_log(an, "warning: control flow into data at 0x%x", a);
                break;
            }
            Insn *ins = decode(an, a);
            if (!ins) {
                if (speculative)
                    FAIL("undecodable at 0x%x", a);
                an_log(an, "warning: undecodable instruction at 0x%x", a);
                break;
            }
            if (img_straddles(&an->img, ins->addr, INSN_END(ins)) || bad_abs(an, ins)) {
                if (speculative)
                    FAIL("misdecode %08x: %s", ins->addr, ins->text);
                an_log(an, "warning: misdecoded instruction at 0x%x (%s); path stopped", a, ins->text);
                break;
            }
            if (overlaps(an, x, ins)) {
                if (speculative)
                    FAIL("overlap at 0x%x", a);
                an_log(an, "warning: overlapping instruction at 0x%x", a);
            }
            if (speculative && strict && looks_junk(ins))
                FAIL("junk %08x: %s", ins->addr, ins->text);
            SET_ADD(&seen, a);
            map_put(&x->new_insns, a, ins);
            const char *mn = ins->mn;
            /* set whenever have_t is true below (find_table returns no
             * empty table); GCC cannot see that */
            uint32_t t = 0;
            if (!strcmp(mn, "jmp")) {
                if (branch_target(ins, &t)) {
                    if (!img_is_code(&an->img, t)) {
                        if (speculative)
                            FAIL("jmp outside code %08x: %s", ins->addr, ins->text);
                    } else {
                        vec_push(&stack, t);
                    }
                } else {
                    uint32_t tbl;
                    Table *tb = find_table(an, x, ins, &tbl);
                    if (tb) {
                        map_put(&x->ntables, tbl, tb);
                        for (size_t i = 0; i < tb->n; i++)
                            vec_push(&stack, tb->targets[i]);
                    }
                }
                break;
            }
            if (is_jcc(mn) || is_loop(mn)) {
                if (!branch_target(ins, &t) || !img_is_code(&an->img, t)) {
                    if (speculative)
                        FAIL("bad branch %08x: %s", ins->addr, ins->text);
                } else {
                    vec_push(&stack, t);
                }
                a = INSN_END(ins);
                continue;
            }
            if (!strcmp(mn, "call")) {
                /* after a call table, t is its last entry, so only that
                 * one is tested for noreturn (kept from the Python version) */
                bool have_t = branch_target(ins, &t);
                if (have_t) {
                    if (!img_is_code(&an->img, t)) {
                        if (speculative)
                            FAIL("call outside code %08x: %s", ins->addr, ins->text);
                    } else {
                        SET_ADD(&x->nfuncs, t);
                        vec_push(&stack, t);
                    }
                } else {
                    uint32_t tbl;
                    Table *tb = find_table(an, x, ins, &tbl);
                    if (tb) {
                        map_put(&x->ncall, tbl, tb);
                        for (size_t i = 0; i < tb->n; i++) {
                            t = tb->targets[i];
                            SET_ADD(&x->nfuncs, t);
                            vec_push(&stack, t);
                        }
                        have_t = true;
                    }
                }
                if (have_t && map_has(&an->noreturn, t))
                    break;
                a = INSN_END(ins);
                continue;
            }
            if (!strcmp(mn, "ret") || !strcmp(mn, "retf") || !strcmp(mn, "iretd") || !strcmp(mn, "iret") ||
                !strcmp(mn, "hlt") || !strcmp(mn, "ud2") || !strcmp(mn, "int3") || !strcmp(mn, "ljmp"))
                break;
            a = INSN_END(ins);
        }
    }
    free(stack.v);
    map_free(&seen);
}

static void merge_map(Map *dst, const Map *src)
{
    for (size_t i = 0; i < src->cap; i++)
        if (src->state[i] == 1)
            map_put(dst, src->keys[i], src->vals[i]);
}

static void merge(Analyzer *an, Explore *x)
{
    merge_map(&an->insns, &x->new_insns);
    merge_map(&an->funcs, &x->nfuncs);
    merge_map(&an->tables, &x->ntables);
    merge_map(&an->call_tables, &x->ncall);
}

void an_explore_merge(Analyzer *an, const uint32_t *seeds, size_t n)
{
    Explore x;
    explore(an, seeds, n, false, true, &x);
    merge(an, &x);
    explore_free(&x);
}

static Insn *covering_insn(const Analyzer *an, uint32_t a)
{
    for (uint32_t k = 0; k < 16; k++) {
        Insn *p = map_get(&an->insns, a - k);
        if (p && INSN_END(p) > a)
            return p;
    }
    return NULL;
}

/* the fixup at src lies in an immediate: immediates are encoded last */
static bool fixup_is_imm(const Insn *ins, uint32_t src)
{
    bool imm = false;
    for (int i = 0; i < ins->nops; i++)
        if (ins->ops[i].kind == OP_IMM)
            imm = true;
    return imm && src + 4 == INSN_END(ins);
}

void an_run(Analyzer *an, const uint32_t *extra, size_t nextra, const uint32_t *noreturn, size_t nnoreturn)
{
    for (size_t i = 0; i < nnoreturn; i++)
        SET_ADD(&an->noreturn, noreturn[i]);
    uint32_t *seeds = xmalloc((nextra + 1) * sizeof *seeds);
    seeds[0] = le_entry(an->le);
    memcpy(seeds + 1, extra, nextra * sizeof *seeds);
    an_explore_merge(an, seeds, nextra + 1);
    free(seeds);
    an_log(an, "certain: %zu insns, %zu funcs", an->insns.n, an->funcs.n);

    /* candidate code pointers from fixups; the value is 2 when one of them
     * is stored outside code (vtables, callback tables), else 1 */
    Map cands = {0};
    for (size_t i = 0; i < an->le->nfix; i++) {
        const Fixup *f = &an->le->fixups[i];
        if ((f->kind != 6 && f->kind != 7) || !img_is_code(&an->img, f->target))
            continue;
        bool src_code = img_is_code(&an->img, f->src);
        if (src_code) {
            Insn *ins = covering_insn(an, f->src);
            if (ins) {
                /* fixup inside a known instruction: only immediates are code pointers */
                if (!fixup_is_imm(ins, f->src))
                    continue;
            } else if (in_data(an, f->src, NULL)) {
                continue;
            }
        }
        uintptr_t v = (uintptr_t)map_get(&cands, f->target);
        if (!src_code)
            v = 2;
        else if (!v)
            v = 1;
        map_put(&cands, f->target, (void *)v);
    }
    an_log(an, "candidates: %zu", cands.n);
    size_t nc;
    uint32_t *sorted = map_sorted_keys(&cands, &nc);
    bool changed = true;
    int rounds = 0;
    while (changed) {
        changed = false;
        rounds++;
        for (size_t i = 0; i < nc; i++) {
            uint32_t t = sorted[i];
            const char *rej = map_get(&an->rejected, t);
            if (map_has(&an->funcs, t) || (rej && !strcmp(rej, "final")))
                continue;
            if (map_has(&an->insns, t)) {
                /* already known instruction (mid-function pointer): make it an entry */
                SET_ADD(&an->funcs, t);
                changed = true;
                continue;
            }
            if (in_data(an, t, NULL)) {
                map_put(&an->rejected, t, "final");
                continue;
            }
            bool from_data = (uintptr_t)map_get(&cands, t) == 2;
            Explore x;
            explore(an, &t, 1, true, !from_data, &x);
            if (x.ok) {
                merge(an, &x);
                changed = true;
                map_del(&an->rejected, t);
            } else {
                map_put(&an->rejected, t, xstrdup(x.reason));
            }
            explore_free(&x);
        }
    }
    free(sorted);
    map_free(&cands);
    an_log(an, "after candidates (%d rounds): %zu insns, %zu funcs, %zu jump tables, %zu call tables, %zu rejected",
           rounds, an->insns.n, an->funcs.n, an->tables.n, an->call_tables.n, an->rejected.n);
}
