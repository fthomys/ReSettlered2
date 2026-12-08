/* Analysed x86 functions to C. Every guest function
 * becomes void f_XXXXXXXX(void) on the CPU state of runtime/cpu.h; jumps
 * inside it are gotos, calls keep the guest stack like the original. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "recomp.h"

enum { FC = 1, FP = 2, FA = 4, FZ = 8, FS = 16, FO = 32, FALL = 63 };

static const struct { const char *sfx; int use; const char *expr; } CONDS[] = {
    {"o", FO, "cpu.of"}, {"no", FO, "!cpu.of"},
    {"b", FC, "cpu.cf"}, {"ae", FC, "!cpu.cf"},
    {"e", FZ, "cpu.zf"}, {"ne", FZ, "!cpu.zf"},
    {"be", FC | FZ, "(cpu.cf | cpu.zf)"}, {"a", FC | FZ, "!(cpu.cf | cpu.zf)"},
    {"s", FS, "cpu.sf"}, {"ns", FS, "!cpu.sf"},
    {"p", FP, "cpu.pf"}, {"np", FP, "!cpu.pf"},
    {"l", FS | FO, "(cpu.sf != cpu.of)"}, {"ge", FS | FO, "(cpu.sf == cpu.of)"},
    {"le", FZ | FS | FO, "(cpu.zf | (cpu.sf != cpu.of))"}, {"g", FZ | FS | FO, "(!cpu.zf & (cpu.sf == cpu.of))"},
};

static int cond_index(const char *sfx)
{
    for (int i = 0; i < (int)(sizeof CONDS / sizeof CONDS[0]); i++)
        if (!strcmp(CONDS[i].sfx, sfx))
            return i;
    return -1;
}

/* the condition of a jcc or setcc, or -1 */
static int cond_of(const char *mn)
{
    if (is_jcc(mn))
        return cond_index(mn + 1);
    if (!strncmp(mn, "set", 3))
        return cond_index(mn + 3);
    return -1;
}

static const char *const STRING_OPS[] = {"movsb", "movsw", "movsd", "stosb", "stosw", "stosd", "lodsb",
                                         "lodsw", "lodsd", "scasb", "scasw", "scasd", "cmpsb", "cmpsw",
                                         "cmpsd", NULL};

static bool is_one_of(const char *s, const char *const *list)
{
    for (; *list; list++)
        if (!strcmp(s, *list))
            return true;
    return false;
}

#define MN(...) is_one_of(mn, (const char *const[]){__VA_ARGS__, NULL})

static bool is_fpu_prefix(uint8_t b)
{
    switch (b) {
    case 0x66: case 0x67: case 0x26: case 0x2e: case 0x36: case 0x3e: case 0x64: case 0x65:
    case 0xf0: case 0xf2: case 0xf3: case 0x9b:
        return true;
    default:
        return false;
    }
}

static bool is_fpu(const Insn *ins)
{
    int i = 0;
    while (i < ins->size && is_fpu_prefix(ins->raw[i]))
        i++;
    return i < ins->size && ins->raw[i] >= 0xD8 && ins->raw[i] <= 0xDF;
}

/* (use, must-def) flag masks of one instruction, without control flow */
static void flags_ud(const Insn *ins, int *use, int *def)
{
    const char *mn = ins->mn;
    *use = 0, *def = 0;
    if (MN("add", "sub", "cmp", "neg", "xadd", "cmpxchg", "and", "or", "xor", "test", "mul", "imul",
           "div", "idiv", "bsf", "bsr", "popfd", "popf")) {
        *def = FALL;
    } else if (MN("adc", "sbb")) {
        *use = FC, *def = FALL;
    } else if (MN("inc", "dec")) {
        *def = FP | FA | FZ | FS | FO;
    } else if (MN("shl", "sal", "shr", "sar", "shld", "shrd")) {
        const Operand *cnt = &ins->ops[ins->nops - 1];
        if (cnt->kind == OP_IMM)
            *def = (cnt->imm & 31) ? FALL : 0;
    } else if (MN("rol", "ror")) {
        const Operand *cnt = &ins->ops[ins->nops - 1];
        if (cnt->kind == OP_IMM)
            *def = (cnt->imm & 31) ? (FC | FO) : 0;
    } else if (MN("rcl", "rcr")) {
        *use = FC | FO;
    } else if (MN("bt", "bts", "btr", "btc")) {
        *def = FC;
    } else if (cond_of(mn) >= 0) {
        *use = CONDS[cond_of(mn)].use;
    } else if (MN("loope", "loopz", "loopne", "loopnz")) {
        *use = FZ;
    } else if (MN("pushfd", "pushf")) {
        *use = FALL;
    } else if (!strcmp(mn, "lahf")) {
        *use = FC | FP | FA | FZ | FS;
    } else if (!strcmp(mn, "sahf")) {
        *def = FC | FP | FA | FZ | FS;
    } else if (MN("clc", "stc")) {
        *def = FC;
    } else if (!strcmp(mn, "cmc")) {
        *use = FC, *def = FC;
    } else if (MN("scasb", "scasw", "scasd", "cmpsb", "cmpsw", "cmpsd")) {
        *def = ins->rep ? 0 : FALL;
    } else if (MN("daa", "das")) {
        *use = FC | FA, *def = FALL;
    } else if (MN("aaa", "aas")) {
        *use = FA, *def = FALL;
    } else if (MN("aam", "aad")) {
        *def = FALL;
    } else if (MN("lar", "lsl", "verr", "verw", "arpl")) {
        *def = FZ;
    } else if (!strcmp(mn, "int")) {
        *def = FC | FZ;
    } else if (!strcmp(mn, "into")) {
        *use = FO;
    } else if (MN("fcomi", "fcomip", "fucomi", "fucomip", "call", "lcall")) {
        *def = FALL;
    }
}

/* ---- program ---- */

struct Body {
    uint32_t entry;
    uint32_t *addrs;
    size_t n;
    U32Vec *succ, *tail;        /* per instruction: internal and external edges */
    Map missing;                /* targets with no decoded instruction */
    Map labels;
    unsigned seg_dynamic;       /* segment bits, see seg_bit() */
    int *live_out;
};

static unsigned seg_bit(const char *seg)
{
    static const char *const segs[] = {"es", "cs", "ss", "ds", "fs", "gs"};
    for (int i = 0; i < 6; i++)
        if (!strcmp(segs[i], seg))
            return 1u << i;
    return 0;
}

static long body_index(const Body *b, uint32_t a)
{
    size_t lo = 0, hi = b->n;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (b->addrs[mid] < a)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < b->n && b->addrs[lo] == a ? (long)lo : -1;
}

static long entry_index(const Program *p, uint32_t t)
{
    size_t lo = 0, hi = p->nentries;
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (p->sorted_entries[mid] < t)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo < p->nentries && p->sorted_entries[lo] == t ? (long)lo : -1;
}

static int *retlive_arr;        /* per sorted entry */
/* Flags each entry reads before it sets them, its own or ones it passes
 * through to a return. Targets of indirect calls and jumps are taken to
 * read none: their union would make every flag live before every such
 * call, and from there in every function. */
static int *livein_arr;

void prog_init(Program *p, Analyzer *an, const uint32_t *noreturn, size_t nnoreturn, bool mode16,
               const char *prefix)
{
    memset(p, 0, sizeof *p);
    p->an = an;
    p->mode16 = mode16;
    p->prefix = prefix;
    p->insns = &an->insns;
    p->tables = &an->tables;
    for (size_t i = 0; i < an->funcs.cap; i++)
        if (an->funcs.state[i] == 1)
            SET_ADD(&p->entries, an->funcs.keys[i]);
    p->sorted_entries = map_sorted_keys(&p->entries, &p->nentries);
    for (size_t i = 0; i < nnoreturn; i++)
        SET_ADD(&p->noreturn, noreturn[i]);
}

static const Table *table_for(const Program *p, const Insn *ins)
{
    if (!ins->nops || ins->ops[0].kind != OP_MEM)
        return NULL;
    return map_get(p->tables, ins->ops[0].disp);
}

/* successor addresses of an instruction inside its function */
static void raw_succs(const Program *p, const Insn *ins, U32Vec *out)
{
    const char *mn = ins->mn;
    out->n = 0;
    if (!strcmp(mn, "jmp")) {
        if (ins->nops && ins->ops[0].kind == OP_IMM) {
            vec_push(out, ins->ops[0].imm);
            return;
        }
        const Table *tb = table_for(p, ins);
        if (tb)
            for (size_t i = 0; i < tb->n; i++)
                if (!vec_has(out, tb->targets[i]))
                    vec_push(out, tb->targets[i]);
        return;
    }
    if (is_jcc(mn) || is_loop(mn)) {
        vec_push(out, ins->ops[0].imm);
        vec_push(out, INSN_END(ins));
        return;
    }
    if (!strcmp(mn, "call")) {
        if (!(ins->nops && ins->ops[0].kind == OP_IMM && map_has(&p->noreturn, ins->ops[0].imm)))
            vec_push(out, INSN_END(ins));
        return;
    }
    if (MN("ret", "retf", "iretd", "iret", "ljmp", "ud2"))
        return;
    vec_push(out, INSN_END(ins));
}

static int cmp_u32(const void *a, const void *b)
{
    uint32_t x = *(const uint32_t *)a, y = *(const uint32_t *)b;
    return x < y ? -1 : x > y;
}

static Body *build_body(Program *p, uint32_t F)
{
    Body *b = xcalloc(1, sizeof *b);
    b->entry = F;
    Map seen = {0}, succ = {0}, tail = {0};
    U32Vec work = {0}, rs = {0};
    vec_push(&work, F);
    while (work.n) {
        uint32_t a = work.v[--work.n];
        if (map_has(&seen, a))
            continue;
        SET_ADD(&seen, a);
        Insn *ins = map_get(p->insns, a);
        if (!ins) {
            SET_ADD(&b->missing, a);
            continue;
        }
        U32Vec *internal = xcalloc(1, sizeof *internal), *external = xcalloc(1, sizeof *external);
        raw_succs(p, ins, &rs);
        for (size_t i = 0; i < rs.n; i++) {
            uint32_t t = rs.v[i];
            if (!map_has(p->insns, t)) {
                SET_ADD(&b->missing, t);
                vec_push(internal, t);
                continue;
            }
            if (t == F)
                vec_push(internal, t);
            else if (map_has(&p->entries, t))
                vec_push(t < ins->addr && t > F ? internal : external, t);
            else
                vec_push(internal, t);
        }
        map_put(&succ, a, internal);
        map_put(&tail, a, external);
        for (size_t i = 0; i < internal->n; i++)
            if (!map_has(&seen, internal->v[i]) && map_has(p->insns, internal->v[i]))
                vec_push(&work, internal->v[i]);
    }
    /* sorted(x for x in seen if x in insns) */
    b->addrs = xmalloc((seen.n + 1) * sizeof *b->addrs);
    for (size_t i = 0; i < seen.cap; i++)
        if (seen.state[i] == 1 && map_has(p->insns, seen.keys[i]))
            b->addrs[b->n++] = seen.keys[i];
    qsort(b->addrs, b->n, sizeof *b->addrs, cmp_u32);
    b->succ = xcalloc(b->n + 1, sizeof *b->succ);
    b->tail = xcalloc(b->n + 1, sizeof *b->tail);
    b->live_out = xcalloc(b->n + 1, sizeof *b->live_out);
    for (size_t i = 0; i < b->n; i++) {
        U32Vec *s = map_get(&succ, b->addrs[i]), *t = map_get(&tail, b->addrs[i]);
        b->succ[i] = *s;
        b->tail[i] = *t;
        free(s);
        free(t);
    }
    if (p->mode16)
        b->seg_dynamic = 63;
    for (size_t i = 0; i < b->n; i++) {
        const Insn *ins = map_get(p->insns, b->addrs[i]);
        if (!strcmp(ins->mn, "lds") || !strcmp(ins->mn, "lss"))
            b->seg_dynamic |= seg_bit(!strcmp(ins->mn, "lds") ? "ds" : "ss");
        else if ((!strcmp(ins->mn, "mov") || !strcmp(ins->mn, "pop")) && ins->nops &&
                 ins->ops[0].kind == OP_REG && (!strcmp(ins->ops[0].reg, "ds") || !strcmp(ins->ops[0].reg, "ss")))
            b->seg_dynamic |= seg_bit(ins->ops[0].reg);
    }
    map_free(&seen);
    map_free(&succ);
    map_free(&tail);
    free(work.v);
    free(rs.v);
    return b;
}

/* flags live on entry of the function at t, as far as known */
static int livein_at(const Program *p, uint32_t t)
{
    long e = entry_index(p, t);
    return e >= 0 ? livein_arr[e] : 0;
}

/* Per-instruction live-out flag masks; returns the flags live on entry. A
 * call defines every flag, since after it they are the callee's, but uses
 * the ones the callee reads on entry; an edge into another entry carries
 * that entry's. */
static int liveness(Program *p, Body *b)
{
    long F = entry_index(p, b->entry);
    int *use = xcalloc(b->n + 1, sizeof *use), *dfn = xcalloc(b->n + 1, sizeof *dfn);
    int *extra = xcalloc(b->n + 1, sizeof *extra), *live_in = xcalloc(b->n + 1, sizeof *live_in);
    long **succ_idx = xcalloc(b->n + 1, sizeof *succ_idx);
    for (size_t i = 0; i < b->n; i++) {
        const Insn *ins = map_get(p->insns, b->addrs[i]);
        flags_ud(ins, &use[i], &dfn[i]);
        if (!strcmp(ins->mn, "ret") || !strcmp(ins->mn, "retf"))
            extra[i] = retlive_arr[F];
        if (!strcmp(ins->mn, "call") && ins->nops && ins->ops[0].kind == OP_IMM)
            use[i] |= livein_at(p, ins->ops[0].imm);
        for (size_t k = 0; k < b->tail[i].n; k++)
            extra[i] |= livein_at(p, b->tail[i].v[k]);
        succ_idx[i] = xmalloc((b->succ[i].n + 1) * sizeof **succ_idx);
        for (size_t k = 0; k < b->succ[i].n; k++)
            succ_idx[i][k] = body_index(b, b->succ[i].v[k]);
        b->live_out[i] = 0;
    }
    bool changed = true;
    while (changed) {
        changed = false;
        for (size_t j = b->n; j-- > 0;) {
            int o = extra[j];
            for (size_t k = 0; k < b->succ[j].n; k++)
                if (succ_idx[j][k] >= 0)
                    o |= live_in[succ_idx[j][k]];
            int in = use[j] | (o & ~dfn[j]);
            if (o != b->live_out[j] || in != live_in[j]) {
                b->live_out[j] = o;
                live_in[j] = in;
                changed = true;
            }
        }
    }
    long start = body_index(b, b->entry);
    int entry_in = start >= 0 ? live_in[start] : 0;
    for (size_t i = 0; i < b->n; i++)
        free(succ_idx[i]);
    free(succ_idx);
    free(use);
    free(dfn);
    free(extra);
    free(live_in);
    return entry_in;
}

void prog_solve(Program *p, bool quiet)
{
    free(retlive_arr);
    free(livein_arr);
    retlive_arr = xcalloc(p->nentries + 1, sizeof *retlive_arr);
    livein_arr = xcalloc(p->nentries + 1, sizeof *livein_arr);
    for (size_t i = 0; i < p->nentries; i++)
        map_put(&p->bodies, p->sorted_entries[i], build_body(p, p->sorted_entries[i]));
    int indirect_need = 0;
    for (int it = 0; it < 50; it++) {
        bool changed = false;
        int new_ind = indirect_need;
        for (size_t e = 0; e < p->nentries; e++) {
            Body *b = map_get(&p->bodies, p->sorted_entries[e]);
            int in = liveness(p, b);
            if ((livein_arr[e] | in) != livein_arr[e]) {
                livein_arr[e] |= in;
                changed = true;
            }
            int rl = retlive_arr[e];
            for (size_t i = 0; i < b->n; i++) {
                const Insn *ins = map_get(p->insns, b->addrs[i]);
                if (!strcmp(ins->mn, "call")) {
                    int need = b->live_out[i];
                    if (ins->nops && ins->ops[0].kind == OP_IMM) {
                        long t = entry_index(p, ins->ops[0].imm);
                        if (t >= 0 && (retlive_arr[t] | need) != retlive_arr[t]) {
                            retlive_arr[t] |= need;
                            changed = true;
                        }
                    } else {
                        new_ind |= need;
                    }
                }
                for (size_t k = 0; k < b->tail[i].n; k++) {
                    long t = entry_index(p, b->tail[i].v[k]);
                    if (t >= 0 && (retlive_arr[t] | rl) != retlive_arr[t]) {
                        retlive_arr[t] |= rl;
                        changed = true;
                    }
                }
                if (!strcmp(ins->mn, "jmp") && ins->nops && ins->ops[0].kind != OP_IMM && !table_for(p, ins))
                    new_ind |= rl;
            }
        }
        if (new_ind != indirect_need) {
            indirect_need = new_ind;
            for (size_t e = 0; e < p->nentries; e++)
                retlive_arr[e] |= indirect_need;
            changed = true;
        }
        if (!changed) {
            if (!quiet) {
                size_t nret = 0, nin = 0;
                for (size_t e = 0; e < p->nentries; e++) {
                    nret += retlive_arr[e] != 0;
                    nin += livein_arr[e] != 0;
                }
                printf("flag liveness converged after %d iterations (indirect-return flags 0x%x, "
                       "%zu functions return flags, %zu read flags on entry)\n", it + 1, indirect_need,
                       nret, nin);
            }
            return;
        }
    }
    if (!quiet)
        printf("warning: flag liveness did not converge\n");
}

/* ---- emitter ---- */

typedef struct {
    Program *prog;
    Body *b;
    const char *segload, *pushp, *popp;
    uint32_t F;
    char **out;
    size_t nout, capout;
    const char *err;            /* NotImplementedError */
    char *resume;               /* the function's setjmp resume check, "" if none */
} Em;

#define NOTIMPL(e, msg) do { (e)->err = (msg); return; } while (0)

static void emit(Em *e, const char *line)
{
    if (e->nout == e->capout) {
        e->capout = e->capout ? e->capout * 2 : 16;
        e->out = xrealloc(e->out, e->capout * sizeof *e->out);
    }
    e->out[e->nout++] = af("    %s", line);
}

typedef struct {
    char *v[48];
    int n;
} Parts;

static void put(Parts *p, char *s)
{
    if (p->n == 48)
        rc_fatal("too many parts in one generated statement");
    p->v[p->n++] = s;
}

static char *joined(Parts *p)
{
    return ajoin(p->v, (size_t)p->n, " ");
}

static const char *UT(int size)
{
    switch (size) {
    case 1: return "uint8_t";
    case 2: return "uint16_t";
    case 4: return "uint32_t";
    case 8: return "uint64_t";
    }
    rc_fatal("operand size %d has no C type", size);
}

static const char *ST_(int size)
{
    switch (size) {
    case 1: return "int8_t";
    case 2: return "int16_t";
    case 4: return "int32_t";
    case 8: return "int64_t";
    }
    rc_fatal("operand size %d has no C type", size);
}

static const char *RDF(int size)
{
    switch (size) {
    case 1: return "RB";
    case 2: return "RW";
    case 4: return "RD";
    case 8: return "RQ";
    }
    rc_fatal("operand size %d has no memory read", size);
}

static const char *WRF(int size)
{
    switch (size) {
    case 1: return "WB";
    case 2: return "WW";
    case 4: return "WD";
    case 8: return "WQ";
    }
    rc_fatal("operand size %d has no memory write", size);
}

static const char *SREG(const char *name)
{
    if (!strcmp(name, "es")) return "SEG_ES";
    if (!strcmp(name, "cs")) return "SEG_CS";
    if (!strcmp(name, "ss")) return "SEG_SS";
    if (!strcmp(name, "ds")) return "SEG_DS";
    if (!strcmp(name, "fs")) return "SEG_FS";
    if (!strcmp(name, "gs")) return "SEG_GS";
    return NULL;
}

static char *reg(const char *name)
{
    static const char *const r32[] = {"eax", "ecx", "edx", "ebx", "esp", "ebp", "esi", "edi"};
    static const char *const R32[] = {"EAX", "ECX", "EDX", "EBX", "ESP", "EBP", "ESI", "EDI"};
    static const char *const small[] = {"ax", "cx", "dx", "bx", "sp", "bp", "si", "di",
                                        "al", "cl", "dl", "bl", "ah", "ch", "dh", "bh"};
    for (int i = 0; i < 8; i++)
        if (!strcmp(name, r32[i]))
            return (char *)R32[i];
    for (int i = 0; i < 16; i++)
        if (!strcmp(name, small[i])) {
            char *u = astrdup(name);
            for (char *c = u; *c; c++)
                *c = (char)(*c - 'a' + 'A');
            return u;
        }
    if (SREG(name))
        return af("cpu.sreg[%s]", SREG(name));
    rc_fatal("unknown register %s", name);
}

static bool seg_dyn(const Em *e, const char *seg)
{
    return (e->b->seg_dynamic & seg_bit(seg)) != 0;
}

static char *ea(Em *e, const Operand *op, const Insn *ins, bool no_seg)
{
    char *parts[3];
    size_t n = 0;
    if (op->base)
        parts[n++] = reg(op->base);
    if (op->index) {
        char *r = reg(op->index);
        parts[n++] = op->scale != 1 ? af("%s * %d", r, op->scale) : r;
    }
    if (op->disp || !n) {
        if (op->disp >= 0xFFFF0000u && n)
            parts[n++] = af("- 0x%x", 0u - op->disp);
        else
            parts[n++] = af("0x%x", op->disp);
    }
    char *s = astr_replace(ajoin(parts, n, " + "), "+ -", "-");
    if (ins->ad16)
        s = af("(uint16_t)(%s)", s);
    if (no_seg)
        return af("(uint32_t)(%s)", s);
    const char *seg = op->seg;
    if (!seg)
        seg = op->base && (!strcmp(op->base, "esp") || !strcmp(op->base, "ebp") || !strcmp(op->base, "sp") ||
                           !strcmp(op->base, "bp")) ? "ss" : "ds";
    if (!strcmp(seg, "es") || !strcmp(seg, "fs") || !strcmp(seg, "gs") || seg_dyn(e, seg))
        return af("(uint32_t)(%s + cpu.sbase[%s])", s, SREG(seg));
    return af("(uint32_t)(%s)", s);
}

/* segment base for DS:ESI-style implicit sources (string ops, xlat) */
static const char *src_base(Em *e, const Insn *ins)
{
    const char *seg = ins->segovr ? ins->segovr : "ds";
    if (!strcmp(seg, "es") || !strcmp(seg, "fs") || !strcmp(seg, "gs") || seg_dyn(e, seg))
        return af("cpu.sbase[%s]", SREG(seg));
    return "0";
}

static char *rd(Em *e, const Operand *op, const Insn *ins, int size)
{
    if (!size)
        size = op->size;
    if (op->kind == OP_REG)
        return reg(op->reg);
    if (op->kind == OP_IMM) {
        const char *var = map_get(&e->prog->runtime_imm, ins->addr);
        if (var)
            return af("(%s)%s", UT(size), var);
        uint32_t v = op->imm;
        if (size == 1)
            v &= 0xFF;
        else if (size == 2)
            v &= 0xFFFF;
        return af("0x%xu", v);
    }
    if (op->kind == OP_MEM)
        return af("%s(%s)", RDF(size), ea(e, op, ins, false));
    rc_fatal("bad operand at 0x%x", ins->addr);
}

static char *wr(Em *e, const Operand *op, const Insn *ins, const char *val, int size)
{
    if (!size)
        size = op->size;
    if (op->kind == OP_REG) {
        if (SREG(op->reg))
            return af("%s(%s, (uint16_t)(%s));", e->segload, SREG(op->reg), val);
        return af("%s = %s;", reg(op->reg), val);
    }
    if (op->kind == OP_MEM)
        return af("%s(%s, %s);", WRF(size), ea(e, op, ins, false), val);
    rc_fatal("bad destination operand at 0x%x", ins->addr);
}

static void szp(Parts *s, const char *r, int bits, int need)
{
    if (need & FZ)
        put(s, af("cpu.zf = %s == 0;", r));
    if (need & FS)
        put(s, af("cpu.sf = (%s >> %d) & 1;", r, bits - 1));
    if (need & FP)
        put(s, af("cpu.pf = PARITY(%s);", r));
}

static char *label(Em *e, uint32_t a)
{
    SET_ADD(&e->b->labels, a);
    return af("L_%08x", a);
}

static char *fn(Em *e, uint32_t t)
{
    return e->prog->mode16 ? af("%s%04x", e->prog->prefix, t) : af("%s%08x", e->prog->prefix, t);
}

/* statement that transfers control to t: internal goto or tail call */
static char *go(Em *e, const Insn *ins, uint32_t t)
{
    long i = body_index(e->b, ins->addr);
    if (i >= 0 && vec_has(&e->b->tail[i], t))
        return af("{ %s(); return; }", fn(e, t));
    if (map_has(&e->b->missing, t))
        return af("{ rt_fallthrough(0x%xu); return; }", t);
    char *lab = label(e, t);
    if (t <= ins->addr)
        return af("{ IRQ_CHECK(); goto %s; }", lab);
    return af("goto %s;", lab);
}

static bool falls_through(const Em *e, const Insn *ins)
{
    const char *mn = ins->mn;
    if (MN("jmp", "ret", "retf", "iretd", "iret", "ljmp", "ud2"))
        return false;
    if (!strcmp(mn, "call") && ins->nops && ins->ops[0].kind == OP_IMM && map_has(&e->prog->noreturn, ins->ops[0].imm))
        return false;
    return true;
}

static bool is_sreg_op(const Operand *o)
{
    return o->kind == OP_REG && SREG(o->reg);
}

typedef void Handler(Em *e, const Insn *ins, int need, int live);

#define H(name) static void i_##name(Em *e, const Insn *ins, int need, int live)
#define OPS (ins->ops)
#define UNUSED (void)need, (void)live

H(mov)
{
    UNUSED;
    const Operand *dst = &OPS[0], *src = &OPS[1];
    if (is_sreg_op(dst))
        return emit(e, af("%s(%s, (uint16_t)(%s));", e->segload, SREG(dst->reg), rd(e, src, ins, 2)));
    if (is_sreg_op(src))
        return emit(e, wr(e, dst, ins, af("cpu.sreg[%s]", SREG(src->reg)), dst->size));
    if (dst->kind == OP_REG && (!strncmp(dst->reg, "cr", 2) || !strncmp(dst->reg, "dr", 2)))
        return emit(e, af("rt_special(0x%xu, \"%s\", 0);", ins->addr, ins->text));
    if (src->kind == OP_REG && (!strncmp(src->reg, "cr", 2) || !strncmp(src->reg, "dr", 2)))
        return emit(e, wr(e, dst, ins, af("rt_special(0x%xu, \"%s\", 0)", ins->addr, ins->text), 0));
    emit(e, wr(e, dst, ins, rd(e, src, ins, dst->size), 0));
}

H(movzx)
{
    UNUSED;
    emit(e, wr(e, &OPS[0], ins, af("(%s)%s", UT(OPS[0].size), rd(e, &OPS[1], ins, 0)), 0));
}

H(movsx)
{
    UNUSED;
    emit(e, wr(e, &OPS[0], ins, af("(%s)(%s)(%s)%s", UT(OPS[0].size), ST_(OPS[0].size), ST_(OPS[1].size),
                                   rd(e, &OPS[1], ins, 0)), 0));
}

H(lea)
{
    UNUSED;
    emit(e, wr(e, &OPS[0], ins, af("(%s)%s", UT(OPS[0].size), ea(e, &OPS[1], ins, true)), 0));
}

H(xchg)
{
    UNUSED;
    const Operand *a = &OPS[0], *b = &OPS[1];
    emit(e, af("{ %s _a = %s, _b = %s;", UT(a->size), rd(e, a, ins, 0), rd(e, b, ins, 0)));
    emit(e, af("  %s", wr(e, a, ins, "_b", 0)));
    emit(e, af("  %s }", wr(e, b, ins, "_a", 0)));
}

H(bswap)
{
    UNUSED;
    char *r = reg(OPS[0].reg);
    emit(e, af("%s = __builtin_bswap32(%s);", r, r));
}

H(cbw) { UNUSED; (void)ins; emit(e, "AX = (uint16_t)(int16_t)(int8_t)AL;"); }
H(cwde) { UNUSED; (void)ins; emit(e, "EAX = (uint32_t)(int32_t)(int16_t)AX;"); }
H(cwd) { UNUSED; (void)ins; emit(e, "DX = (AX & 0x8000) ? 0xFFFF : 0;"); }
H(cdq) { UNUSED; (void)ins; emit(e, "EDX = (uint32_t)((int32_t)EAX >> 31);"); }
H(nop) { UNUSED; (void)e; (void)ins; }

H(xlatb)
{
    UNUSED;
    const char *bx = ins->ad16 ? "(uint16_t)(BX + AL)" : "(EBX + AL)";
    emit(e, af("AL = RB((uint32_t)(%s + %s));", bx, src_base(e, ins)));
}

H(push)
{
    UNUSED;
    const Operand *op = &OPS[0];
    const char *P = e->pushp;
    int size;
    if (op->kind == OP_IMM) {
        size = ins->op16 ? 2 : 4;
    } else if (is_sreg_op(op)) {
        size = ins->op16 ? 2 : 4;
        return emit(e, af("%s%d(cpu.sreg[%s]);", P, size * 8, SREG(op->reg)));
    } else {
        size = op->size;
    }
    char *v = rd(e, op, ins, size);
    if (strstr(v, "SP"))
        emit(e, af("{ %s _v = %s; %s%d(_v); }", UT(size), v, P, size * 8));
    else
        emit(e, af("%s%d(%s);", P, size * 8, v));
}

H(pop)
{
    UNUSED;
    const Operand *op = &OPS[0];
    const char *Q = e->popp;
    if (is_sreg_op(op)) {
        int size = ins->op16 ? 2 : 4;
        return emit(e, af("%s(%s, (uint16_t)%s%d());", e->segload, SREG(op->reg), Q, size * 8));
    }
    int size = op->size;
    if (op->kind == OP_REG)
        emit(e, af("{ %s _v = %s%d(); %s = _v; }", UT(size), Q, size * 8, reg(op->reg)));
    else
        emit(e, af("{ %s _v = %s%d(); %s }", UT(size), Q, size * 8, wr(e, op, ins, "_v", size)));
}

H(pushal)
{
    UNUSED;
    const char *P = e->pushp;
    if (ins->op16)
        emit(e, af("{ uint16_t _t = SP; %s16(AX); %s16(CX); %s16(DX); %s16(BX); %s16(_t); %s16(BP); %s16(SI); %s16(DI); }",
                   P, P, P, P, P, P, P, P));
    else
        emit(e, af("{ uint32_t _t = ESP; %s32(EAX); %s32(ECX); %s32(EDX); %s32(EBX); %s32(_t); %s32(EBP); %s32(ESI); %s32(EDI); }",
                   P, P, P, P, P, P, P, P));
}

H(popal)
{
    UNUSED;
    const char *Q = e->popp;
    if (ins->op16)
        emit(e, af("DI = %s16(); SI = %s16(); BP = %s16(); SP += 2; BX = %s16(); DX = %s16(); CX = %s16(); AX = %s16();",
                   Q, Q, Q, Q, Q, Q, Q));
    else
        emit(e, af("EDI = %s32(); ESI = %s32(); EBP = %s32(); ESP += 4; EBX = %s32(); EDX = %s32(); ECX = %s32(); EAX = %s32();",
                   Q, Q, Q, Q, Q, Q, Q));
}

H(pushfd)
{
    UNUSED;
    if (ins->op16)
        emit(e, af("%s16((uint16_t)GET_EFLAGS());", e->pushp));
    else
        emit(e, af("%s32(GET_EFLAGS());", e->pushp));
}

H(popfd)
{
    UNUSED;
    if (ins->op16)
        emit(e, af("SET_EFLAGS((GET_EFLAGS() & 0xFFFF0000u) | %s16());", e->popp));
    else
        emit(e, af("SET_EFLAGS(%s32());", e->popp));
}

H(enter)
{
    UNUSED;
    uint32_t size = OPS[0].imm & 0xFFFF;
    uint32_t level = OPS[1].imm & 31;
    if (e->prog->mode16) {
        if (level)
            NOTIMPL(e, "16-bit enter with nesting");
        return emit(e, af("RPUSH16(BP); BP = SP; SP -= 0x%x;", size));
    }
    if (level == 0)
        return emit(e, af("PUSH32(EBP); EBP = ESP; ESP -= 0x%x;", size));
    emit(e, "{ PUSH32(EBP); uint32_t _f = ESP;");
    for (uint32_t i = 1; i < level; i++)
        emit(e, af("  PUSH32(RD(EBP - %u));", 4 * i));
    emit(e, af("  PUSH32(_f); EBP = _f; ESP -= 0x%x; }", size));
}

H(leave)
{
    UNUSED;
    if (ins->op16)
        emit(e, af("SP = BP; BP = %s16();", e->popp));
    else
        emit(e, af("ESP = EBP; EBP = %s32();", e->popp));
}

static void arith(Em *e, const Insn *ins, int need, const char *kind, bool write)
{
    const Operand *dst = &OPS[0], *src = &OPS[1];
    int size = dst->size, bits = size * 8;
    const char *t = UT(size);
    char *a = rd(e, dst, ins, 0);
    char *bv = rd(e, src, ins, size);
    Parts s = {0};
    put(&s, af("{ %s _a = %s, _b = %s;", t, a, bv));
    bool addsub = false;
    if (!strcmp(kind, "add")) {
        addsub = true;
        put(&s, af("%s _r = (%s)(_a + _b);", t, t));
        if (need & FC)
            put(&s, "cpu.cf = _r < _a;");
        if (need & FO)
            put(&s, af("cpu.of = (((_a ^ _r) & (_b ^ _r)) >> %d) & 1;", bits - 1));
    } else if (!strcmp(kind, "adc")) {
        addsub = true;
        put(&s, af("uint64_t _t = (uint64_t)_a + _b + cpu.cf; %s _r = (%s)_t;", t, t));
        if (need & FC)
            put(&s, af("cpu.cf = (_t >> %d) & 1;", bits));
        if (need & FO)
            put(&s, af("cpu.of = (((_a ^ _r) & (_b ^ _r)) >> %d) & 1;", bits - 1));
    } else if (!strcmp(kind, "sub")) {
        addsub = true;
        put(&s, af("%s _r = (%s)(_a - _b);", t, t));
        if (need & FC)
            put(&s, "cpu.cf = _a < _b;");
        if (need & FO)
            put(&s, af("cpu.of = (((_a ^ _b) & (_a ^ _r)) >> %d) & 1;", bits - 1));
    } else if (!strcmp(kind, "sbb")) {
        addsub = true;
        put(&s, af("uint32_t _c = cpu.cf; %s _r = (%s)(_a - _b - _c);", t, t));
        if (need & FC)
            put(&s, "cpu.cf = (uint64_t)_a < (uint64_t)_b + _c;");
        if (need & FO)
            put(&s, af("cpu.of = (((_a ^ _b) & (_a ^ _r)) >> %d) & 1;", bits - 1));
    } else {
        const char *op = !strcmp(kind, "and") ? "&" : !strcmp(kind, "or") ? "|" : "^";
        put(&s, af("%s _r = _a %s _b;", t, op));
        if (need & FC)
            put(&s, "cpu.cf = 0;");
        if (need & FO)
            put(&s, "cpu.of = 0;");
        if (need & FA)
            put(&s, "cpu.af = 0;");
    }
    if (addsub && (need & FA))
        put(&s, "cpu.af = ((_a ^ _b ^ _r) >> 4) & 1;");
    szp(&s, "_r", bits, need);
    if (write)
        put(&s, wr(e, dst, ins, "_r", 0));
    put(&s, "}");
    emit(e, joined(&s));
}

H(add)
{
    (void)live;
    const Operand *dst = &OPS[0], *src = &OPS[1];
    if (!need && dst->kind == OP_REG) {
        char *r = reg(dst->reg);
        return emit(e, af("%s = (%s)(%s + %s);", r, UT(dst->size), r, rd(e, src, ins, dst->size)));
    }
    arith(e, ins, need, "add", true);
}

H(sub)
{
    (void)live;
    const Operand *dst = &OPS[0], *src = &OPS[1];
    if (!need && dst->kind == OP_REG) {
        char *r = reg(dst->reg);
        return emit(e, af("%s = (%s)(%s - %s);", r, UT(dst->size), r, rd(e, src, ins, dst->size)));
    }
    arith(e, ins, need, "sub", true);
}

H(adc) { (void)live; arith(e, ins, need, "adc", true); }
H(sbb) { (void)live; arith(e, ins, need, "sbb", true); }
H(cmp) { (void)live; if (need) arith(e, ins, need, "sub", false); }
H(and) { (void)live; arith(e, ins, need, "and", true); }
H(or) { (void)live; arith(e, ins, need, "or", true); }
H(test) { (void)live; if (need) arith(e, ins, need, "and", false); }

H(xor)
{
    (void)live;
    const Operand *dst = &OPS[0], *src = &OPS[1];
    if (dst->kind == OP_REG && src->kind == OP_REG && dst->size == src->size && !strcmp(dst->reg, src->reg)) {
        Parts s = {0};
        put(&s, wr(e, dst, ins, "0", 0));
        if (need & FC) put(&s, "cpu.cf = 0;");
        if (need & FO) put(&s, "cpu.of = 0;");
        if (need & FA) put(&s, "cpu.af = 0;");
        if (need & FZ) put(&s, "cpu.zf = 1;");
        if (need & FS) put(&s, "cpu.sf = 0;");
        if (need & FP) put(&s, "cpu.pf = 1;");
        return emit(e, joined(&s));
    }
    arith(e, ins, need, "xor", true);
}

static void incdec(Em *e, const Insn *ins, int need, char delta)
{
    const Operand *dst = &OPS[0];
    int size = dst->size, bits = size * 8;
    const char *t = UT(size);
    Parts s = {0};
    put(&s, af("{ %s _a = %s; %s _r = (%s)(_a %c 1);", t, rd(e, dst, ins, 0), t, t, delta));
    if (need & FO) {
        uint32_t sign = 1u << (bits - 1);
        put(&s, af(delta == '+' ? "cpu.of = _r == 0x%xu;" : "cpu.of = _a == 0x%xu;", sign));
    }
    if (need & FA)
        put(&s, "cpu.af = ((_a ^ 1 ^ _r) >> 4) & 1;");
    szp(&s, "_r", bits, need);
    put(&s, af("%s }", wr(e, dst, ins, "_r", 0)));
    emit(e, joined(&s));
}

H(inc) { (void)live; incdec(e, ins, need, '+'); }
H(dec) { (void)live; incdec(e, ins, need, '-'); }

H(neg)
{
    (void)live;
    const Operand *dst = &OPS[0];
    int size = dst->size, bits = size * 8;
    const char *t = UT(size);
    Parts s = {0};
    put(&s, af("{ %s _a = %s; %s _r = (%s)(0 - _a);", t, rd(e, dst, ins, 0), t, t));
    if (need & FC)
        put(&s, "cpu.cf = _a != 0;");
    if (need & FO)
        put(&s, af("cpu.of = _a == 0x%xu;", 1u << (bits - 1)));
    if (need & FA)
        put(&s, "cpu.af = ((_a ^ _r) >> 4) & 1;");
    szp(&s, "_r", bits, need);
    put(&s, af("%s }", wr(e, dst, ins, "_r", 0)));
    emit(e, joined(&s));
}

H(not)
{
    UNUSED;
    emit(e, wr(e, &OPS[0], ins, af("(%s)~%s", UT(OPS[0].size), rd(e, &OPS[0], ins, 0)), 0));
}

static const Operand ONE = {OP_IMM, 1, NULL, 1, NULL, NULL, NULL, 0, 0};

static void shift(Em *e, const Insn *ins, int need, int live, const char *kind)
{
    const Operand *dst = &OPS[0];
    const Operand *cnt = ins->nops > 1 ? &OPS[1] : &ONE;
    int size = dst->size, bits = size * 8;
    const char *t = UT(size), *st = ST_(size);
    bool cnst = cnt->kind == OP_IMM;
    const char *cexpr;
    int flags;
    if (cnst) {
        uint32_t c = cnt->imm & 31;
        if (c == 0)
            return;
        cexpr = af("%u", c);
        flags = need;
    } else {
        cexpr = "_c";
        flags = live & FALL;    /* count may be 0: old flags stay, so all live ones are computed */
    }
    Parts s = {0};
    if (!cnst)
        put(&s, af("{ uint32_t _c = %s & 31; if (_c) {", rd(e, cnt, ins, 0)));
    else
        put(&s, "{");
    put(&s, af("%s _a = %s; %s _r;", t, rd(e, dst, ins, 0), t));
    if (!strcmp(kind, "shl")) {
        put(&s, af("uint64_t _t = (uint64_t)_a << %s; _r = (%s)_t;", cexpr, t));
        if (flags & FC)
            put(&s, af("cpu.cf = (_t >> %d) & 1;", bits));
        if (flags & FO)
            put(&s, af("cpu.of = ((_r >> %d) & 1) ^ ((_t >> %d) & 1);", bits - 1, bits));
    } else if (!strcmp(kind, "shr")) {
        put(&s, af("_r = (%s)((uint32_t)_a >> %s);", t, cexpr));
        if (flags & FC)
            put(&s, af("cpu.cf = ((uint32_t)_a >> (%s - 1)) & 1;", cexpr));
        if (flags & FO)
            put(&s, af("cpu.of = (_a >> %d) & 1;", bits - 1));
    } else if (!strcmp(kind, "sar")) {
        put(&s, af("int32_t _s = (%s)_a; _r = (%s)(_s >> %s);", st, t, cexpr));
        if (flags & FC)
            put(&s, af("cpu.cf = (_s >> (%s - 1)) & 1;", cexpr));
        if (flags & FO)
            put(&s, "cpu.of = 0;");
    } else {
        put(&s, af("uint32_t _k = %s %% %d;", cexpr, bits));
        if (!strcmp(kind, "rol")) {
            put(&s, af("_r = (%s)((_a << _k) | ((uint32_t)_a >> ((%d - _k) %% %d)));", t, bits, bits));
            if (flags & FC)
                put(&s, "cpu.cf = _r & 1;");
            if (flags & FO)
                put(&s, af("cpu.of = ((_r >> %d) ^ _r) & 1;", bits - 1));
        } else {
            put(&s, af("_r = (%s)(((uint32_t)_a >> _k) | (_a << ((%d - _k) %% %d)));", t, bits, bits));
            if (flags & FC)
                put(&s, af("cpu.cf = (_r >> %d) & 1;", bits - 1));
            if (flags & FO)
                put(&s, af("cpu.of = ((_r >> %d) ^ (_r >> %d)) & 1;", bits - 1, bits - 2));
        }
        flags &= FC | FO;
    }
    if (!strcmp(kind, "shl") || !strcmp(kind, "shr") || !strcmp(kind, "sar")) {
        szp(&s, "_r", bits, flags);
        if (flags & FA)
            put(&s, "cpu.af = 0;");
    }
    put(&s, wr(e, dst, ins, "_r", 0));
    put(&s, cnst ? "}" : "}}");
    emit(e, joined(&s));
}

H(shl) { shift(e, ins, need, live, "shl"); }
H(shr) { shift(e, ins, need, live, "shr"); }
H(sar) { shift(e, ins, need, live, "sar"); }
H(rol) { shift(e, ins, need, live, "rol"); }
H(ror) { shift(e, ins, need, live, "ror"); }

static void rc(Em *e, const Insn *ins, const char *f)
{
    const Operand *dst = &OPS[0];
    const Operand *cnt = ins->nops > 1 ? &OPS[1] : &ONE;
    emit(e, wr(e, dst, ins, af("(%s)%s(%s, %s, %d)", UT(dst->size), f, rd(e, dst, ins, 0), rd(e, cnt, ins, 0),
                               dst->size * 8), 0));
}

H(rcl) { UNUSED; rc(e, ins, "RCL"); }
H(rcr) { UNUSED; rc(e, ins, "RCR"); }

static void shxd(Em *e, const Insn *ins, int need, int live, bool left)
{
    const Operand *dst = &OPS[0], *src = &OPS[1], *cnt = &OPS[2];
    int size = dst->size, bits = size * 8;
    const char *t = UT(size);
    bool cnst = cnt->kind == OP_IMM;
    int flags = cnst ? need : (live & FALL);
    char *cx = af("(%s & 31)", rd(e, cnt, ins, 0));
    Parts s = {0};
    put(&s, af("{ uint32_t _c = %s; if (_c) { %s _a = %s, _b = %s; %s _r;", cx, t, rd(e, dst, ins, 0),
               rd(e, src, ins, 0), t));
    if (bits == 32) {
        if (left) {
            put(&s, "uint64_t _t = ((uint64_t)_a << 32 | _b) << _c; _r = (uint32_t)(_t >> 32);");
            if (flags & FC)
                put(&s, "cpu.cf = (_a >> (32 - _c)) & 1;");
        } else {
            put(&s, "uint64_t _t = ((uint64_t)_b << 32 | _a) >> _c; _r = (uint32_t)_t;");
            if (flags & FC)
                put(&s, "cpu.cf = (_a >> (_c - 1)) & 1;");
        }
    } else {
        if (left) {
            put(&s, "uint64_t _t = (((uint64_t)_a << 16 | _b) << _c); _r = (uint16_t)(_t >> 16);");
            if (flags & FC)
                put(&s, "cpu.cf = (_t >> 32) & 1;");
        } else {
            put(&s, "uint64_t _t = (((uint64_t)_b << 16 | _a) >> _c); _r = (uint16_t)_t;");
            if (flags & FC)
                put(&s, "cpu.cf = (((uint64_t)_b << 16 | _a) >> (_c - 1)) & 1;");
        }
    }
    if (flags & FO)
        put(&s, af("cpu.of = ((_r ^ _a) >> %d) & 1;", bits - 1));
    szp(&s, "_r", bits, flags);
    put(&s, wr(e, dst, ins, "_r", 0));
    put(&s, "}}");
    emit(e, joined(&s));
}

H(shld) { shxd(e, ins, need, live, true); }
H(shrd) { shxd(e, ins, need, live, false); }

static const char *acc(int size)
{
    return size == 1 ? "AL" : size == 2 ? "AX" : "EAX";
}

H(mul)
{
    (void)live;
    const Operand *src = &OPS[0];
    int size = src->size;
    char *v = rd(e, src, ins, 0);
    if (size == 1)
        emit(e, af("{ uint16_t _t = (uint16_t)(AL * %s); AX = _t; cpu.cf = cpu.of = (_t >> 8) != 0; }", v));
    else if (size == 2)
        emit(e, af("{ uint32_t _t = (uint32_t)AX * %s; AX = (uint16_t)_t; DX = (uint16_t)(_t >> 16); "
                   "cpu.cf = cpu.of = (_t >> 16) != 0; }", v));
    else
        emit(e, af("{ uint64_t _t = (uint64_t)EAX * %s; EAX = (uint32_t)_t; EDX = (uint32_t)(_t >> 32); "
                   "cpu.cf = cpu.of = EDX != 0; }", v));
    if (need & (FZ | FS | FP)) {
        if (size != 1 && size != 2 && size != 4)
            rc_fatal("mul of size %d", size);
        Parts s = {0};
        szp(&s, acc(size), size * 8, need);
        emit(e, joined(&s));
    }
}

H(imul)
{
    (void)live;
    if (ins->nops == 1) {
        const Operand *src = &OPS[0];
        int size = src->size;
        char *v = rd(e, src, ins, 0);
        if (size == 1)
            emit(e, af("{ int16_t _t = (int16_t)((int8_t)AL * (int8_t)%s); AX = (uint16_t)_t; "
                       "cpu.cf = cpu.of = _t != (int8_t)_t; }", v));
        else if (size == 2)
            emit(e, af("{ int32_t _t = (int32_t)(int16_t)AX * (int16_t)%s; AX = (uint16_t)_t; "
                       "DX = (uint16_t)(_t >> 16); cpu.cf = cpu.of = _t != (int16_t)_t; }", v));
        else
            emit(e, af("{ int64_t _t = (int64_t)(int32_t)EAX * (int32_t)%s; EAX = (uint32_t)_t; "
                       "EDX = (uint32_t)((uint64_t)_t >> 32); cpu.cf = cpu.of = _t != (int32_t)_t; }", v));
        return;
    }
    const Operand *dst, *a, *b;
    if (ins->nops == 2)
        dst = &OPS[0], a = &OPS[0], b = &OPS[1];
    else
        dst = &OPS[0], a = &OPS[1], b = &OPS[2];
    int size = dst->size;
    const char *st = ST_(size);
    emit(e, af("{ int64_t _t = (int64_t)(%s)%s * (%s)%s; %s cpu.cf = cpu.of = _t != (%s)_t; }", st,
               rd(e, a, ins, 0), st, rd(e, b, ins, size), wr(e, dst, ins, af("(%s)_t", UT(size)), 0), st));
    if (need & (FZ | FS | FP)) {
        Parts s = {0};
        szp(&s, rd(e, dst, ins, 0), size * 8, need);
        emit(e, joined(&s));
    }
}

H(div)
{
    UNUSED;
    const Operand *src = &OPS[0];
    char *v = rd(e, src, ins, 0);
    uint32_t a = ins->addr;
    if (src->size == 1)
        emit(e, af("{ uint8_t _d = %s; uint16_t _n = AX; if (!_d || _n / _d > 0xFF) rt_div0(0x%xu); "
                   "else { AL = (uint8_t)(_n / _d); AH = (uint8_t)(_n %% _d); } }", v, a));
    else if (src->size == 2)
        emit(e, af("{ uint16_t _d = %s; uint32_t _n = ((uint32_t)DX << 16) | AX; "
                   "if (!_d || _n / _d > 0xFFFF) rt_div0(0x%xu); "
                   "else { AX = (uint16_t)(_n / _d); DX = (uint16_t)(_n %% _d); } }", v, a));
    else
        emit(e, af("{ uint32_t _d = %s; uint64_t _n = ((uint64_t)EDX << 32) | EAX; "
                   "if (!_d || _n / _d > 0xFFFFFFFFull) rt_div0(0x%xu); "
                   "else { EAX = (uint32_t)(_n / _d); EDX = (uint32_t)(_n %% _d); } }", v, a));
}

H(idiv)
{
    UNUSED;
    const Operand *src = &OPS[0];
    char *v = rd(e, src, ins, 0);
    uint32_t a = ins->addr;
    if (src->size == 1)
        emit(e, af("{ int8_t _d = (int8_t)%s; int16_t _n = (int16_t)AX; "
                   "if (!_d) rt_div0(0x%xu); else { int32_t _q = _n / _d; "
                   "if (_q != (int8_t)_q) rt_div0(0x%xu); else { AL = (uint8_t)_q; AH = (uint8_t)(_n %% _d); } } }",
                   v, a, a));
    else if (src->size == 2)
        emit(e, af("{ int16_t _d = (int16_t)%s; int32_t _n = (int32_t)(((uint32_t)DX << 16) | AX); "
                   "if (!_d) rt_div0(0x%xu); else { int64_t _q = (int64_t)_n / _d; "
                   "if (_q != (int16_t)_q) rt_div0(0x%xu); else { AX = (uint16_t)_q; DX = (uint16_t)(_n %% _d); } } }",
                   v, a, a));
    else
        /* -2^63 / -1 overflows in C as well, and on an x86-64 host that is
         * a SIGFPE where the guest expects its divide error */
        emit(e, af("{ int32_t _d = (int32_t)%s; int64_t _n = (int64_t)(((uint64_t)EDX << 32) | EAX); "
                   "if (!_d || (_d == -1 && (uint64_t)_n == 0x8000000000000000ull)) rt_div0(0x%xu); "
                   "else { int64_t _q = _n / _d; "
                   "if (_q != (int32_t)_q) rt_div0(0x%xu); else { EAX = (uint32_t)_q; EDX = (uint32_t)(_n %% _d); } } }",
                   v, a, a));
}

static int bit_length(int v)
{
    int n = 0;
    while (v) {
        n++;
        v >>= 1;
    }
    return n;
}

static void bt(Em *e, const Insn *ins, const char *op)
{
    const Operand *dst = &OPS[0], *src = &OPS[1];
    int size = dst->size, bits = size * 8;
    const char *t = UT(size);
    Parts s = {0};
    char *w;
    if (dst->kind == OP_MEM && src->kind == OP_REG) {
        char *a = ea(e, dst, ins, false);
        put(&s, af("{ int32_t _o = (%s)%s; uint32_t _p = %s + (uint32_t)((_o >> %d) * %d); "
                   "uint32_t _k = (uint32_t)_o & %d; %s _v = %s(_p);",
                   ST_(size), rd(e, src, ins, 0), a, 3 + (bit_length(bits) - 4), size, bits - 1, t, RDF(size)));
        w = af("%s(_p, _v);", WRF(size));
    } else {
        put(&s, af("{ uint32_t _k = %s & %d; %s _v = %s;", rd(e, src, ins, 0), bits - 1, t, rd(e, dst, ins, 0)));
        w = wr(e, dst, ins, "_v", 0);
    }
    put(&s, "cpu.cf = (_v >> _k) & 1;");
    if (!strcmp(op, "bts"))
        put(&s, af("_v |= (%s)(1u << _k); %s", t, w));
    else if (!strcmp(op, "btr"))
        put(&s, af("_v &= (%s)~(1u << _k); %s", t, w));
    else if (!strcmp(op, "btc"))
        put(&s, af("_v ^= (%s)(1u << _k); %s", t, w));
    put(&s, "}");
    emit(e, joined(&s));
}

H(bt) { UNUSED; bt(e, ins, "bt"); }
H(bts) { UNUSED; bt(e, ins, "bts"); }
H(btr) { UNUSED; bt(e, ins, "btr"); }
H(btc) { UNUSED; bt(e, ins, "btc"); }

H(bsf)
{
    UNUSED;
    emit(e, af("{ uint32_t _v = %s; cpu.zf = _v == 0; if (_v) %s }", rd(e, &OPS[1], ins, 0),
               wr(e, &OPS[0], ins, af("(%s)__builtin_ctz(_v)", UT(OPS[0].size)), 0)));
}

H(bsr)
{
    UNUSED;
    emit(e, af("{ uint32_t _v = %s; cpu.zf = _v == 0; if (_v) %s }", rd(e, &OPS[1], ins, 0),
               wr(e, &OPS[0], ins, af("(%s)(31 - __builtin_clz(_v))", UT(OPS[0].size)), 0)));
}

H(xadd)
{
    (void)live;
    const Operand *dst = &OPS[0], *src = &OPS[1];
    int size = dst->size;
    const char *t = UT(size);
    Parts s = {0};
    put(&s, af("{ %s _a = %s, _b = %s; %s _r = (%s)(_a + _b);", t, rd(e, dst, ins, 0), rd(e, src, ins, 0), t, t));
    if (need & FC)
        put(&s, "cpu.cf = _r < _a;");
    if (need & FO)
        put(&s, af("cpu.of = (((_a ^ _r) & (_b ^ _r)) >> %d) & 1;", size * 8 - 1));
    if (need & FA)
        put(&s, "cpu.af = ((_a ^ _b ^ _r) >> 4) & 1;");
    szp(&s, "_r", size * 8, need);
    /* A memory destination is written first, while the registers of its
     * address still hold their old values (xadd [eax], eax). Between
     * registers the destination goes last, so xadd eax, eax leaves the
     * sum, as the CPU does. */
    if (dst->kind == OP_MEM) {
        put(&s, wr(e, dst, ins, "_r", 0));
        put(&s, af("%s }", wr(e, src, ins, "_a", 0)));
    } else {
        put(&s, wr(e, src, ins, "_a", 0));
        put(&s, af("%s }", wr(e, dst, ins, "_r", 0)));
    }
    emit(e, joined(&s));
}

H(cmpxchg)
{
    UNUSED;
    const Operand *dst = &OPS[0], *src = &OPS[1];
    int size = dst->size;
    if (size != 1 && size != 2 && size != 4)
        rc_fatal("cmpxchg of size %d", size);
    const char *a = acc(size);
    emit(e, af("{ %s _d = %s; FLAGS_SUB(%s, _d, %d); if (cpu.zf) %s else %s = _d; }", UT(size), rd(e, dst, ins, 0),
               a, size * 8, wr(e, dst, ins, rd(e, src, ins, 0), 0), a));
}

H(clc) { UNUSED; (void)ins; emit(e, "cpu.cf = 0;"); }
H(stc) { UNUSED; (void)ins; emit(e, "cpu.cf = 1;"); }
H(cmc) { UNUSED; (void)ins; emit(e, "cpu.cf ^= 1;"); }
H(cld) { UNUSED; (void)ins; emit(e, "cpu.df = 0;"); }
H(std) { UNUSED; (void)ins; emit(e, "cpu.df = 1;"); }
H(cli) { UNUSED; (void)ins; emit(e, "rt_cli();"); }
H(sti) { UNUSED; (void)ins; emit(e, "rt_sti();"); }

H(lahf)
{
    UNUSED;
    (void)ins;
    emit(e, "AH = (uint8_t)((cpu.sf << 7) | (cpu.zf << 6) | (cpu.af << 4) | (cpu.pf << 2) | 2 | cpu.cf);");
}

H(sahf)
{
    UNUSED;
    (void)ins;
    emit(e, "{ uint8_t _f = AH; cpu.sf = (_f >> 7) & 1; cpu.zf = (_f >> 6) & 1; cpu.af = (_f >> 4) & 1; "
            "cpu.pf = (_f >> 2) & 1; cpu.cf = _f & 1; }");
}

H(aam)
{
    UNUSED;
    uint32_t base = ins->nops ? (OPS[0].imm & 0xFF) : 10;
    /* aam 0 raises the divide error; emitted as C it would divide by zero */
    if (!base) {
        emit(e, af("rt_div0(0x%xu);", ins->addr));
        return;
    }
    emit(e, af("{ uint8_t _a = AL; AH = _a / %u; AL = _a %% %u; cpu.zf = AL == 0; cpu.sf = AL >> 7; cpu.pf = PARITY(AL); }",
               base, base));
}

H(aad)
{
    UNUSED;
    uint32_t base = ins->nops ? (OPS[0].imm & 0xFF) : 10;
    emit(e, af("{ AL = (uint8_t)(AL + AH * %u); AH = 0; cpu.zf = AL == 0; cpu.sf = AL >> 7; cpu.pf = PARITY(AL); }",
               base));
}

static void lseg(Em *e, const Insn *ins, const char *seg)
{
    const Operand *dst = &OPS[0], *src = &OPS[1];
    char *a = ea(e, src, ins, false);
    int size = dst->size;
    emit(e, af("{ uint32_t _p = %s; %s _o = %s(_p); %s(%s, RW(_p + %d)); %s = _o; }", a, UT(size), RDF(size),
               e->segload, seg, size, reg(dst->reg)));
}

H(les) { UNUSED; lseg(e, ins, "SEG_ES"); }
H(lds) { UNUSED; lseg(e, ins, "SEG_DS"); }
H(lfs) { UNUSED; lseg(e, ins, "SEG_FS"); }
H(lgs) { UNUSED; lseg(e, ins, "SEG_GS"); }
H(lss) { UNUSED; lseg(e, ins, "SEG_SS"); }

static void special(Em *e, const Insn *ins, const Operand *dst, const char *arg)
{
    char *call = af("rt_special(0x%xu, \"%s\", %s)", ins->addr, ins->mn, arg);
    if (dst)
        emit(e, wr(e, dst, ins, af("(%s)%s", UT(dst->size), call), 0));
    else
        emit(e, af("%s;", call));
}

H(smsw) { UNUSED; special(e, ins, &OPS[0], "0"); }
H(sldt) { UNUSED; special(e, ins, &OPS[0], "0"); }
H(str) { UNUSED; special(e, ins, &OPS[0], "0"); }
H(lar) { UNUSED; special(e, ins, &OPS[0], rd(e, &OPS[1], ins, 0)); }
H(lsl) { UNUSED; special(e, ins, &OPS[0], rd(e, &OPS[1], ins, 0)); }
H(verr) { UNUSED; special(e, ins, NULL, rd(e, &OPS[0], ins, 0)); }
H(sidt) { UNUSED; special(e, ins, NULL, ea(e, &OPS[0], ins, false)); }
H(arpl) { UNUSED; (void)ins; NOTIMPL(e, "arpl"); }
H(cpuid) { UNUSED; special(e, ins, NULL, "0"); }

H(in)
{
    UNUSED;
    const Operand *dst = &OPS[0], *port = &OPS[1];
    const char *p = port->kind == OP_IMM ? rd(e, port, ins, 2) : "DX";
    emit(e, af("%s = rt_in%d(%s);", reg(dst->reg), dst->size * 8, p));
}

H(out)
{
    UNUSED;
    const Operand *port = &OPS[0], *src = &OPS[1];
    const char *p = port->kind == OP_IMM ? rd(e, port, ins, 2) : "DX";
    emit(e, af("rt_out%d(%s, %s);", src->size * 8, p, reg(src->reg)));
}

static void strio(Em *e, const Insn *ins, bool out, int size)
{
    char *step = af("STR_STEP(%d)", size);
    char *one;
    if (out)
        one = af("rt_out%d(DX, %s(ESI + %s)); ESI += %s;", size * 8, RDF(size), src_base(e, ins), step);
    else
        one = af("%s(EDI + cpu.sbase[SEG_ES], rt_in%d(DX)); EDI += %s;", WRF(size), size * 8, step);
    if (ins->rep)
        emit(e, af("while (ECX) { %s ECX--; }", one));
    else
        emit(e, one);
}

H(insb) { UNUSED; strio(e, ins, false, 1); }
H(insd) { UNUSED; strio(e, ins, false, 4); }
H(outsb) { UNUSED; strio(e, ins, true, 1); }
H(outsd) { UNUSED; strio(e, ins, true, 4); }

static void string_op(Em *e, const Insn *ins)
{
    size_t l = strlen(ins->mn);
    char *base = astrdup(ins->mn);
    base[l - 1] = 0;
    char sfx = ins->mn[l - 1];
    const char *sb = src_base(e, ins);
    if (ins->ad16 && !e->prog->mode16)
        NOTIMPL(e, "16-bit address string op");
    const char *arg = (!strcmp(base, "stos") || !strcmp(base, "scas")) ? "" : sb;
    const char *pre = "";
    if (ins->rep) {
        if (!strcmp(base, "scas") || !strcmp(base, "cmps"))
            pre = ins->rep == REP_REP ? "repe_" : "repne_";
        else
            pre = "rep_";
    }
    emit(e, af("%s%s%s%c(%s);", e->prog->mode16 ? "rm_" : "", pre, base, sfx, arg));
}

H(jecxz) { UNUSED; emit(e, af("if (ECX == 0) %s", go(e, ins, OPS[0].imm))); }
H(jcxz) { UNUSED; emit(e, af("if (CX == 0) %s", go(e, ins, OPS[0].imm))); }

H(loop)
{
    UNUSED;
    emit(e, af("if (--%s != 0) %s", ins->ad16 ? "CX" : "ECX", go(e, ins, OPS[0].imm)));
}

H(loope)
{
    UNUSED;
    emit(e, af("if (--%s != 0 && cpu.zf) %s", ins->ad16 ? "CX" : "ECX", go(e, ins, OPS[0].imm)));
}

H(loopne)
{
    UNUSED;
    emit(e, af("if (--%s != 0 && !cpu.zf) %s", ins->ad16 ? "CX" : "ECX", go(e, ins, OPS[0].imm)));
}

H(jmp)
{
    UNUSED;
    const Operand *op = &OPS[0];
    if (op->kind == OP_IMM)
        return emit(e, go(e, ins, op->imm));
    const Table *tb = table_for(e->prog, ins);
    if (tb) {
        char *a = ea(e, op, ins, false);
        emit(e, af("switch (RD(%s)) {", a));
        U32Vec done = {0};
        for (size_t i = 0; i < tb->n; i++) {
            uint32_t t = tb->targets[i];
            if (vec_has(&done, t))
                continue;
            vec_push(&done, t);
            emit(e, af("case 0x%xu: %s", t, go(e, ins, t)));
        }
        free(done.v);
        emit(e, af("default: rt_bad_jump(0x%xu, RD(%s)); return;", ins->addr, a));
        emit(e, "}");
        return;
    }
    if (e->prog->mode16)
        return emit(e, af("%sdispatch(%s); return;", e->prog->prefix, rd(e, op, ins, 2)));
    emit(e, af("rt_jump(%s); return;", rd(e, op, ins, 4)));
}

H(ljmp)
{
    UNUSED;
    if (e->prog->mode16)
        return emit(e, af("rt_unimpl(0x%xu, \"far jump in real-mode code\"); return;", ins->addr));
    const Operand *op = &OPS[0];
    if (op->kind == OP_MEM)
        return emit(e, af("rt_jump(RD(%s)); return;", ea(e, op, ins, false)));
    uint32_t off = ins->nops > 1 ? OPS[1].imm : op->imm;
    emit(e, af("rt_jump(0x%xu); return;", off));
}

H(call)
{
    UNUSED;
    const Operand *op = &OPS[0];
    uint32_t ret = INSN_END(ins);
    if (e->prog->mode16) {
        if (op->kind == OP_IMM)
            return emit(e, af("RCALL(%s, 0x%xu, 0x%xu);", fn(e, op->imm), ret, ins->addr));
        return emit(e, af("RCALLI(%sdispatch, %s, 0x%xu, 0x%xu);", e->prog->prefix, rd(e, op, ins, 2), ret, ins->addr));
    }
    if (seg_dyn(e, "ds"))
        emit(e, af("if (cpu.sbase[SEG_DS]) rt_ds_warning(0x%xu);", ins->addr));
    if (op->kind == OP_IMM) {
        uint32_t t = op->imm;
        if (e->resume[0] && map_has(&e->prog->entries, t))
            return emit(e, af("CALLR(%s, 0x%xu, 0x%xu, %s);", fn(e, t), ret, ins->addr, e->resume));
        if (map_has(&e->prog->entries, t))
            return emit(e, af("CALL(%s, 0x%xu, 0x%xu);", fn(e, t), ret, ins->addr));
        if (e->resume[0])
            return emit(e, af("CALLIR(0x%xu, 0x%xu, 0x%xu, %s);", t, ret, ins->addr, e->resume));
        return emit(e, af("CALLI(0x%xu, 0x%xu, 0x%xu);", t, ret, ins->addr));
    }
    if (e->resume[0])
        return emit(e, af("CALLIR(%s, 0x%xu, 0x%xu, %s);", rd(e, op, ins, 4), ret, ins->addr,
                          e->resume));
    emit(e, af("CALLI(%s, 0x%xu, 0x%xu);", rd(e, op, ins, 4), ret, ins->addr));
}

H(lcall)
{
    UNUSED;
    if (e->prog->mode16)
        return emit(e, af("rt_unimpl(0x%xu, \"far call in real-mode code\"); return;", ins->addr));
    const Operand *op = &OPS[0];
    uint32_t ret = INSN_END(ins);
    if (op->kind == OP_MEM)
        emit(e, af("{ uint32_t _o = RD(%s); PUSH32(cpu.sreg[SEG_CS]); CALLI(_o, 0x%xu, 0x%xu); }",
                   ea(e, op, ins, false), ret, ins->addr));
    else
        emit(e, af("{ PUSH32(cpu.sreg[SEG_CS]); CALLI(0x%xu, 0x%xu, 0x%xu); }", OPS[1].imm, ret, ins->addr));
}

H(ret)
{
    UNUSED;
    uint32_t n = ins->nops ? OPS[0].imm : 0;
    emit(e, af(e->prog->mode16 ? "RRET(%u);" : "RET(%u);", n));
}

H(retf)
{
    UNUSED;
    uint32_t n = ins->nops ? OPS[0].imm : 0;
    if (e->prog->mode16)
        return emit(e, af("cpu.last_ret = RPOP16(); (void)RPOP16(); SP += %u; return;", n));
    emit(e, af("cpu.last_ret = RD(ESP); ESP += %u; return;", 8 + n));
}

H(iretd)
{
    UNUSED;
    (void)ins;
    emit(e, "{ cpu.last_ret = RD(ESP); uint32_t _f = RD(ESP + 8); ESP += 12; SET_EFLAGS(_f); return; }");
}

H(iret)
{
    UNUSED;
    (void)ins;
    if (e->prog->mode16)
        return emit(e, "{ cpu.last_ret = RPOP16(); (void)RPOP16(); uint16_t _f = RPOP16(); "
                       "SET_EFLAGS((GET_EFLAGS() & 0xFFFF0000u) | _f); return; }");
    emit(e, "{ cpu.last_ret = RW(ESP); uint16_t _f = RW(ESP + 4); ESP += 6; "
            "SET_EFLAGS((GET_EFLAGS() & 0xFFFF0000u) | _f); return; }");
}

H(int)
{
    UNUSED;
    emit(e, af("%s(0x%x);", e->prog->mode16 ? "rt_int_rm" : "rt_int", OPS[0].imm & 0xFF));
}

H(int3) { UNUSED; (void)ins; emit(e, "rt_int(3);"); }
H(into) { UNUSED; (void)ins; emit(e, "if (cpu.of) rt_int(4);"); }
H(hlt) { UNUSED; (void)ins; emit(e, "rt_hlt();"); }
H(ud2) { UNUSED; emit(e, af("rt_unimpl(0x%xu, \"ud2\"); return;", ins->addr)); }

static const struct { const char *name; Handler *h; } HANDLERS[] = {
    {"mov", i_mov}, {"movzx", i_movzx}, {"movsx", i_movsx}, {"lea", i_lea}, {"xchg", i_xchg},
    {"bswap", i_bswap}, {"cbw", i_cbw}, {"cwde", i_cwde}, {"cwd", i_cwd}, {"cdq", i_cdq},
    {"nop", i_nop}, {"wait", i_nop}, {"fwait", i_nop}, {"fnop", i_nop}, {"xlatb", i_xlatb},
    {"push", i_push}, {"pop", i_pop}, {"pushal", i_pushal}, {"pushad", i_pushal}, {"pushaw", i_pushal},
    {"popal", i_popal}, {"popad", i_popal}, {"popaw", i_popal}, {"pushfd", i_pushfd}, {"pushf", i_pushfd},
    {"popfd", i_popfd}, {"popf", i_popfd}, {"enter", i_enter}, {"leave", i_leave},
    {"add", i_add}, {"sub", i_sub}, {"adc", i_adc}, {"sbb", i_sbb}, {"cmp", i_cmp}, {"and", i_and},
    {"or", i_or}, {"xor", i_xor}, {"test", i_test}, {"inc", i_inc}, {"dec", i_dec}, {"neg", i_neg},
    {"not", i_not}, {"shl", i_shl}, {"sal", i_shl}, {"shr", i_shr}, {"sar", i_sar}, {"rol", i_rol},
    {"ror", i_ror}, {"rcl", i_rcl}, {"rcr", i_rcr}, {"shld", i_shld}, {"shrd", i_shrd},
    {"mul", i_mul}, {"imul", i_imul}, {"div", i_div}, {"idiv", i_idiv},
    {"bt", i_bt}, {"bts", i_bts}, {"btr", i_btr}, {"btc", i_btc}, {"bsf", i_bsf}, {"bsr", i_bsr},
    {"xadd", i_xadd}, {"cmpxchg", i_cmpxchg}, {"clc", i_clc}, {"stc", i_stc}, {"cmc", i_cmc},
    {"cld", i_cld}, {"std", i_std}, {"cli", i_cli}, {"sti", i_sti}, {"lahf", i_lahf}, {"sahf", i_sahf},
    {"aam", i_aam}, {"aad", i_aad}, {"les", i_les}, {"lds", i_lds}, {"lfs", i_lfs}, {"lgs", i_lgs},
    {"lss", i_lss}, {"smsw", i_smsw}, {"sldt", i_sldt}, {"str", i_str}, {"lar", i_lar}, {"lsl", i_lsl},
    {"verr", i_verr}, {"verw", i_verr}, {"sidt", i_sidt}, {"sgdt", i_sidt}, {"arpl", i_arpl},
    {"cpuid", i_cpuid}, {"rdtsc", i_cpuid}, {"clts", i_cpuid}, {"in", i_in}, {"out", i_out},
    {"insb", i_insb}, {"insd", i_insd}, {"outsb", i_outsb}, {"outsd", i_outsd},
    {"jecxz", i_jecxz}, {"jcxz", i_jcxz}, {"loop", i_loop}, {"loope", i_loope}, {"loopne", i_loopne},
    {"jmp", i_jmp}, {"ljmp", i_ljmp}, {"call", i_call}, {"lcall", i_lcall}, {"ret", i_ret},
    {"retf", i_retf}, {"iretd", i_iretd}, {"iret", i_iret}, {"int", i_int}, {"int3", i_int3},
    {"into", i_into}, {"hlt", i_hlt}, {"ud2", i_ud2},
};

static const char *const ARITH[] = {"+", "*", "com", "comp", "-", "-r", "/", "/r"};

/* x87 is decoded from the raw opcode bytes because disassemblers disagree
 * on operand order for the fsub/fsubr/fdiv/fdivr register forms. */
static void fpu(Em *e, const Insn *ins)
{
    int i = 0;
    while (is_fpu_prefix(ins->raw[i]))
        i++;
    uint8_t opc = ins->raw[i], modrm = ins->raw[i + 1];
    int mod = modrm >> 6, rg = (modrm >> 3) & 7, rm = modrm & 7;
    if (mod != 3) {
        const Operand *mem = NULL;
        for (int k = 0; k < ins->nops && !mem; k++)
            if (OPS[k].kind == OP_MEM)
                mem = &OPS[k];
        if (!mem)
            NOTIMPL(e, "fpu: no memory operand");
        char *a = ea(e, mem, ins, false);
        if (opc == 0xD8 || opc == 0xDC || opc == 0xDA || opc == 0xDE) {
            char *v = opc == 0xD8 ? af("FLD32(%s)", a)
                    : opc == 0xDC ? af("FLD64(%s)", a)
                    : opc == 0xDA ? af("(fpreg)(int32_t)RD(%s)", a)
                    : af("(fpreg)(int16_t)RW(%s)", a);
            const char *k = ARITH[rg];
            if (!strcmp(k, "com"))
                return emit(e, af("FCOM(ST(0), %s);", v));
            if (!strcmp(k, "comp"))
                return emit(e, af("FCOM(ST(0), %s); FPOP();", v));
            if (k[strlen(k) - 1] == 'r')
                return emit(e, af("ST(0) = %s %c ST(0);", v, k[0]));
            return emit(e, af("ST(0) = ST(0) %s %s;", k, v));
        }
        if (opc == 0xD9) {
            switch (rg) {
            case 0: return emit(e, af("FPUSH(FLD32(%s));", a));
            case 2: return emit(e, af("FST32(%s, ST(0));", a));
            case 3: return emit(e, af("FST32(%s, ST(0)); FPOP();", a));
            case 4: return emit(e, af("FLDENV(%s);", a));
            case 5: return emit(e, af("cpu.fcw = RW(%s);", a));
            case 6: return emit(e, af("FNSTENV(%s);", a));
            case 7: return emit(e, af("WW(%s, cpu.fcw);", a));
            }
        }
        if (opc == 0xDB) {
            switch (rg) {
            case 0: return emit(e, af("FPUSH((fpreg)(int32_t)RD(%s));", a));
            case 1: return emit(e, af("WD(%s, (uint32_t)(int32_t)F_(trunc)(ST(0))); FPOP();", a));
            case 2: return emit(e, af("WD(%s, (uint32_t)FIST32(ST(0)));", a));
            case 3: return emit(e, af("WD(%s, (uint32_t)FIST32(ST(0))); FPOP();", a));
            case 5: return emit(e, af("FPUSH(FLD80(%s));", a));
            case 7: return emit(e, af("FST80(%s, ST(0)); FPOP();", a));
            }
        }
        if (opc == 0xDD) {
            switch (rg) {
            case 0: return emit(e, af("FPUSH(FLD64(%s));", a));
            case 1: return emit(e, af("WQ(%s, (uint64_t)(int64_t)F_(trunc)(ST(0))); FPOP();", a));
            case 2: return emit(e, af("FST64(%s, ST(0));", a));
            case 3: return emit(e, af("FST64(%s, ST(0)); FPOP();", a));
            case 4: return emit(e, af("FRSTOR(%s);", a));
            case 6: return emit(e, af("FNSAVE(%s);", a));
            case 7: return emit(e, af("WW(%s, FSTSW());", a));
            }
        }
        if (opc == 0xDF) {
            switch (rg) {
            case 0: return emit(e, af("FPUSH((fpreg)(int16_t)RW(%s));", a));
            case 1: return emit(e, af("WW(%s, (uint16_t)(int16_t)F_(trunc)(ST(0))); FPOP();", a));
            case 2: return emit(e, af("WW(%s, (uint16_t)FIST16(ST(0)));", a));
            case 3: return emit(e, af("WW(%s, (uint16_t)FIST16(ST(0))); FPOP();", a));
            case 5: return emit(e, af("FPUSH((fpreg)(int64_t)RQ(%s));", a));
            case 7: return emit(e, af("WQ(%s, (uint64_t)FIST64(ST(0))); FPOP();", a));
            }
        }
        NOTIMPL(e, af("fpu mem 0x%x/%d", opc, rg));
    }
    /* register forms */
    int r = rm;
    if (opc == 0xD8) {
        const char *k = ARITH[rg];
        if (!strcmp(k, "com"))
            return emit(e, af("FCOM(ST(0), ST(%d));", r));
        if (!strcmp(k, "comp"))
            return emit(e, af("FCOM(ST(0), ST(%d)); FPOP();", r));
        if (k[strlen(k) - 1] == 'r')
            return emit(e, af("ST(0) = ST(%d) %c ST(0);", r, k[0]));
        return emit(e, af("ST(0) = ST(0) %s ST(%d);", k, r));
    }
    if (opc == 0xDC || opc == 0xDE) {
        const char *pop = opc == 0xDE ? " FPOP();" : "";
        if (opc == 0xDE && modrm == 0xD9)
            return emit(e, "FCOM(ST(0), ST(1)); FPOP(); FPOP();");
        if (rg == 2 || rg == 3)
            return emit(e, af("FCOM(ST(0), ST(%d));%s", r, (rg == 3 || opc == 0xDE) ? " FPOP();" : ""));
        /* DC/DE: ST(i) = ST(i) op ST(0); E0 subr, E8 sub, F0 divr, F8 div */
        char *k;
        switch (rg) {
        case 0: k = af("ST(%d) + ST(0)", r); break;
        case 1: k = af("ST(%d) * ST(0)", r); break;
        case 4: k = af("ST(0) - ST(%d)", r); break;
        case 5: k = af("ST(%d) - ST(0)", r); break;
        case 6: k = af("ST(0) / ST(%d)", r); break;
        default: k = af("ST(%d) / ST(0)", r); break;
        }
        return emit(e, af("ST(%d) = %s;%s", r, k, pop));
    }
    if (opc == 0xD9) {
        if (rg == 0)
            return emit(e, af("{ fpreg _t = ST(%d); FPUSH(_t); }", r));
        if (rg == 1)
            return emit(e, af("{ fpreg _t = ST(0); ST(0) = ST(%d); ST(%d) = _t; }", r, r));
        if (rg == 3)
            return emit(e, af("ST(%d) = ST(0); FPOP();", r));
        static const struct { uint8_t m; const char *c; } M[] = {
            {0xD0, ""}, {0xE0, "ST(0) = -ST(0);"}, {0xE1, "ST(0) = F_(fabs)(ST(0));"},
            {0xE4, "FCOM(ST(0), 0.0L);"}, {0xE5, "FXAM();"},
            {0xE8, "FPUSH(1.0L);"}, {0xE9, "FPUSH(3.32192809488736234787031942948939018L);"},
            {0xEA, "FPUSH(1.44269504088896340735992468100189214L);"},
            {0xEB, "FPUSH(3.14159265358979323846264338327950288L);"},
            {0xEC, "FPUSH(0.301029995663981195213738894724493027L);"},
            {0xED, "FPUSH(0.693147180559945309417232121458176568L);"}, {0xEE, "FPUSH(0.0L);"},
            {0xF0, "ST(0) = F_(exp2)(ST(0)) - (fpreg)1.0L;"},
            {0xF1, "ST(1) = ST(1) * F_(log2)(ST(0)); FPOP();"},
            {0xF2, "ST(0) = F_(tan)(ST(0)); FPUSH(1.0L);"},
            {0xF3, "ST(1) = F_(atan2)(ST(1), ST(0)); FPOP();"},
            {0xF4, "{ fpreg _v = ST(0); int _e = F_(ilogb)(_v); ST(0) = (fpreg)_e; FPUSH(F_(scalbn)(_v, -_e)); }"},
            {0xF5, "{ ST(0) = F_(remainder)(ST(0), ST(1)); cpu.fsw &= ~FSW_C2; }"},
            {0xF6, "cpu.ftop = (cpu.ftop - 1) & 7;"}, {0xF7, "cpu.ftop = (cpu.ftop + 1) & 7;"},
            {0xF8, "FPREM();"}, {0xF9, "ST(1) = ST(1) * F_(log2)(ST(0) + (fpreg)1.0L); FPOP();"},
            {0xFA, "ST(0) = F_(sqrt)(ST(0));"},
            {0xFB, "{ fpreg _t = ST(0); ST(0) = F_(sin)(_t); FPUSH(F_(cos)(_t)); }"},
            {0xFC, "ST(0) = FROUND(ST(0));"}, {0xFD, "ST(0) = F_(ldexp)(ST(0), (int)F_(trunc)(ST(1)));"},
            {0xFE, "ST(0) = F_(sin)(ST(0));"}, {0xFF, "ST(0) = F_(cos)(ST(0));"},
        };
        for (size_t k = 0; k < sizeof M / sizeof M[0]; k++)
            if (M[k].m == modrm)
                return emit(e, M[k].c);
    }
    if (opc == 0xDA && modrm == 0xE9)
        return emit(e, "FCOM(ST(0), ST(1)); FPOP(); FPOP();");
    if (opc == 0xDB) {
        if (modrm == 0xE2)
            return emit(e, "cpu.fsw &= 0x7F00;");
        if (modrm == 0xE3)
            return emit(e, "FNINIT();");
        if (modrm == 0xE0 || modrm == 0xE1 || modrm == 0xE4)
            return;             /* feni/fdisi/fsetpm: no-ops */
        if (modrm >= 0xE8 && modrm <= 0xF7)
            return emit(e, af("FCOMI(ST(0), ST(%d));", r));
    }
    if (opc == 0xDD) {
        switch (rg) {
        case 0: return;         /* ffree */
        case 2: return emit(e, af("ST(%d) = ST(0);", r));
        case 3: return emit(e, af("ST(%d) = ST(0); FPOP();", r));
        case 4: return emit(e, af("FCOM(ST(0), ST(%d));", r));
        case 5: return emit(e, af("FCOM(ST(0), ST(%d)); FPOP();", r));
        }
    }
    if (opc == 0xDF) {
        if (modrm == 0xE0)
            return emit(e, "AX = FSTSW();");
        if (modrm >= 0xE8 && modrm <= 0xF7)
            return emit(e, af("FCOMI(ST(0), ST(%d)); FPOP();", r));
    }
    NOTIMPL(e, af("fpu reg 0x%x 0x%x", opc, modrm));
}

static void insn(Em *e, const Insn *ins, int live)
{
    const char *mn = ins->mn;
    if (is_fpu(ins))
        return fpu(e, ins);
    int u, d;
    flags_ud(ins, &u, &d);
    int need = d & live;
    for (size_t i = 0; i < sizeof HANDLERS / sizeof HANDLERS[0]; i++)
        if (!strcmp(HANDLERS[i].name, mn))
            return HANDLERS[i].h(e, ins, need, live);
    int c = cond_of(mn);
    if (c >= 0 && mn[0] == 'j')
        return emit(e, af("if (%s) %s", CONDS[c].expr, go(e, ins, OPS[0].imm)));
    if (c >= 0)
        return emit(e, wr(e, &OPS[0], ins, af("(uint8_t)(%s ? 1 : 0)", CONDS[c].expr), 0));
    if (is_one_of(mn, STRING_OPS))
        return string_op(e, ins);
    NOTIMPL(e, "unsupported");
}

char *prog_generate(Program *p, uint32_t entry, int *unimpl)
{
    Body *b = map_get(&p->bodies, entry);
    Em em = {0}, *e = &em;
    e->prog = p;
    e->b = b;
    e->F = entry;
    e->segload = p->mode16 ? "rm_load_seg" : "rt_load_seg";
    e->pushp = p->mode16 ? "RPUSH" : "PUSH";
    e->popp = p->mode16 ? "RPOP" : "POP";
    map_clear(&b->labels);
    /* The game's longjmp lands behind a call to setjmp, in a function whose
     * frame is still active. The runtime unwinds the calls above it
     * (rt_ret_mismatch), and every call in that function checks whether
     * the return it sees is such a landing place. */
    Buf resume = {0};
    for (size_t k = 0; p->setjmp_fn && k < b->n; k++) {
        const Insn *ins = map_get(p->insns, b->addrs[k]);
        if (strcmp(ins->mn, "call") || ins->ops[0].kind != OP_IMM || ins->ops[0].imm != p->setjmp_fn)
            continue;
        buf_addf(&resume, "if (cpu.last_ret == 0x%xu) goto L_%08x; ", INSN_END(ins), INSN_END(ins));
        SET_ADD(&b->labels, INSN_END(ins));
    }
    e->resume = resume.len ? af("{ %.*s}", (int)resume.len, resume.s) : astrdup("");
    buf_free(&resume);
    char ***outs = xmalloc((b->n + 1) * sizeof *outs);
    size_t *nouts = xmalloc((b->n + 1) * sizeof *nouts);
    for (size_t k = 0; k < b->n; k++) {
        uint32_t a = b->addrs[k];
        const Insn *ins = map_get(p->insns, a);
        e->out = NULL;
        e->nout = e->capout = 0;
        e->err = NULL;
        insn(e, ins, b->live_out[k]);
        if (e->err) {
            e->nout = 0;
            e->out = xrealloc(e->out, 16 * sizeof *e->out);
            e->capout = 16;
            e->out[e->nout++] = af("    rt_unimpl(0x%xu, \"%s (%s)\"); return;", a, ins->text, e->err);
        }
        /* fallthrough into a non-adjacent block */
        bool has_next = k + 1 < b->n;
        if (falls_through(e, ins) && (!has_next || INSN_END(ins) != b->addrs[k + 1]))
            emit(e, go(e, ins, INSN_END(ins)));
        outs[k] = e->out;
        nouts[k] = e->nout;
    }
    /* The game's functions are f_X_orig; f_X is the weak alias (GAME_FN in
     * funcs.h) that a mod can replace (runtime/mod.h). */
    Buf out = {0};
    if (p->mode16)
        buf_addf(&out, "void %s(void)\n{", fn(e, entry));
    else
        buf_addf(&out, "void %s_orig(void)\n{", fn(e, entry));
    SET_ADD(&b->labels, entry);
    /* Blocks are in address order; code shared with an earlier function
     * (a common epilogue) can sit below the entry. */
    if (b->n && b->addrs[0] != entry)
        buf_addf(&out, "\n    goto L_%08x;", entry);
    for (size_t k = 0; k < b->n; k++) {
        uint32_t a = b->addrs[k];
        const Insn *ins = map_get(p->insns, a);
        if (map_has(&b->labels, a) || a == entry)
            buf_addf(&out, "\nL_%08x:;", a);
        buf_addf(&out, "\n    /* %08x: %s */", a, ins->text);
        for (size_t j = 0; j < nouts[k]; j++) {
            buf_add(&out, "\n");
            buf_add(&out, outs[k][j]);
        }
        free(outs[k]);
    }
    buf_add(&out, "\n}");
    free(outs);
    free(nouts);
    char *res = astrdup(out.s);
    buf_free(&out);
    /* code.count('rt_unimpl(') */
    for (const char *q = res; (q = strstr(q, "rt_unimpl(")); q++)
        (*unimpl)++;
    return res;
}
