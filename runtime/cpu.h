/* Guest CPU state and memory access used by the recompiled code.
 *
 * Guest linear addresses are 32-bit offsets into one 4 GiB host
 * reservation at a fixed host address, so translated code addresses
 * guest memory as MEM + (uint32_t)addr.
 */
#ifndef S2R_CPU_H
#define S2R_CPU_H

#include <stdint.h>
#include <string.h>

/* The runtime's variables the game code uses. On Windows TinyCC links the
 * game code like a program that takes them from a DLL (tccpe.c), and such
 * variables have to be declared as imports there; it then reads them
 * through a table, as it does through the GOT on Linux and macOS. The DLL
 * gcc builds (S2R_GCC_MODULE, module_tcc.c) reads them the same way, through
 * the __imp_ pointers the program fills in. Empty for the runtime itself
 * and for the build with make. */
#if defined(_WIN32) && (defined(__TINYC__) || defined(S2R_GCC_MODULE))
#define RT_DATA __declspec(dllimport)
#else
#define RT_DATA
#endif

/* Where the guest's 4 GiB live in the host's address space. Phones' kernels
 * give an app 39 bits of addresses (512 GiB), with the libraries and the
 * stack at the top, so on Android ARM64 they go low. TinyCC sees the same
 * macros (module_tcc.c defines __ANDROID__ for it). */
#if defined(__ANDROID__) && defined(__aarch64__)
#define MEMBASE 0x1000000000ULL
#else
#define MEMBASE 0x100000000000ULL
#endif
#define MEM ((uint8_t *)MEMBASE)

typedef union {
    uint32_t d;
    uint16_t w;
    struct { uint8_t l, h; } b;
} Reg32;

enum { SEG_ES, SEG_CS, SEG_SS, SEG_DS, SEG_FS, SEG_GS };

/* x87 registers. The runtime and the game code TinyCC compiles at start
 * (module_tcc.c) must agree on the layout of cpu, so this depends on the
 * target alone: MinGW's long double has 80 bits, TinyCC's on Windows 64,
 * and Android's has 128 bits computed in software, which TinyCC lacks
 * (module_tcc.c tells it __ANDROID__). The 80-bit format where both have
 * it, double everywhere else. */
#if defined(__x86_64__) && !defined(_WIN32) && !defined(__ANDROID__)
typedef long double fpreg;
#define FPREG_80 1
#else
typedef double fpreg;
#endif

typedef struct CPU {
    Reg32 r[8];                 /* eax ecx edx ebx esp ebp esi edi */
    uint32_t cf, pf, af, zf, sf, of, df, ifl;
    uint16_t sreg[6];
    uint32_t sbase[6];
    uint32_t last_ret;          /* return address popped by the last RET */
    /* x87 */
    fpreg st[8];
    uint32_t ftop;
    uint16_t fcw, fsw, ftw;
} CPU;

extern RT_DATA CPU cpu;

#define EAX cpu.r[0].d
#define ECX cpu.r[1].d
#define EDX cpu.r[2].d
#define EBX cpu.r[3].d
#define ESP cpu.r[4].d
#define EBP cpu.r[5].d
#define ESI cpu.r[6].d
#define EDI cpu.r[7].d
#define AX cpu.r[0].w
#define CX cpu.r[1].w
#define DX cpu.r[2].w
#define BX cpu.r[3].w
#define SP cpu.r[4].w
#define BP cpu.r[5].w
#define SI cpu.r[6].w
#define DI cpu.r[7].w
#define AL cpu.r[0].b.l
#define CL cpu.r[1].b.l
#define DL cpu.r[2].b.l
#define BL cpu.r[3].b.l
#define AH cpu.r[0].b.h
#define CH cpu.r[1].b.h
#define DH cpu.r[2].b.h
#define BH cpu.r[3].b.h

typedef uint16_t u16u __attribute__((aligned(1), may_alias));
typedef uint32_t u32u __attribute__((aligned(1), may_alias));
typedef uint64_t u64u __attribute__((aligned(1), may_alias));
typedef float f32u __attribute__((aligned(1), may_alias));
typedef double f64u __attribute__((aligned(1), may_alias));

static inline uint8_t RB(uint32_t a) { return MEM[a]; }
static inline uint16_t RW(uint32_t a) { return *(u16u *)(MEM + a); }
static inline uint32_t RD(uint32_t a) { return *(u32u *)(MEM + a); }
static inline uint64_t RQ(uint32_t a) { return *(u64u *)(MEM + a); }
static inline void WB(uint32_t a, uint8_t v) { MEM[a] = v; }
static inline void WW(uint32_t a, uint16_t v) { *(u16u *)(MEM + a) = v; }
static inline void WD(uint32_t a, uint32_t v) { *(u32u *)(MEM + a) = v; }
static inline void WQ(uint32_t a, uint64_t v) { *(u64u *)(MEM + a) = v; }

static inline void PUSH32(uint32_t v) { ESP -= 4; WD(ESP, v); }
static inline void PUSH16(uint16_t v) { ESP -= 2; WW(ESP, v); }
static inline uint32_t POP32(void) { uint32_t v = RD(ESP); ESP += 4; return v; }
static inline uint16_t POP16(void) { uint16_t v = RW(ESP); ESP += 2; return v; }

static inline uint32_t PARITY(uint32_t v) { return !__builtin_parity(v & 0xFF); }

/* runtime services called from generated code */
typedef void (*GuestFn)(void);

void rt_call(uint32_t target);              /* indirect call (ret addr already pushed) */
void rt_jump(uint32_t target);              /* indirect tail jump */
void rt_bad_ret(uint32_t expected, uint32_t site);
void rt_bad_jump(uint32_t site, uint32_t target);
void rt_unimpl(uint32_t site, const char *text);
void rt_fallthrough(uint32_t site);
void rt_int(uint32_t n);
void rt_div0(uint32_t site);
void rt_load_seg(int seg, uint16_t sel);
void rt_ds_warning(uint32_t site);
void rt_hlt(void);
void rt_cli(void);
void rt_sti(void);
uint8_t rt_in8(uint16_t port);
uint16_t rt_in16(uint16_t port);
uint32_t rt_in32(uint16_t port);
void rt_out8(uint16_t port, uint8_t v);
void rt_out16(uint16_t port, uint16_t v);
void rt_out32(uint16_t port, uint32_t v);
uint32_t rt_special(uint32_t site, const char *what, uint32_t arg);

extern RT_DATA volatile int rt_irq_pending;
void rt_service_irq(void);
#define IRQ_CHECK() do { if (__builtin_expect(rt_irq_pending, 0)) rt_service_irq(); } while (0)

/* Call protocol. The guest return address goes on the guest stack as
 * usual and onto a shadow stack of expected return addresses. When a RET
 * pops a different address (push/ret jumps, longjmp-style unwinding),
 * rt_ret_mismatch() either runs the code at that address as a
 * continuation or tells the caller to return so an outer frame can take
 * over. */
extern RT_DATA uint32_t rt_shadow[];
extern RT_DATA uint32_t rt_shadow_top;
#define SHADOW_MAX (1u << 20)
int rt_ret_mismatch(uint32_t expected, uint32_t site);
static inline void SHADOW_PUSH(uint32_t r) {
    if (__builtin_expect(rt_shadow_top >= SHADOW_MAX, 0)) rt_bad_ret(r, 0);
    rt_shadow[rt_shadow_top++] = r;
}
#define CALL(fn, ret, site) do { PUSH32(ret); SHADOW_PUSH(ret); fn(); rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0) && rt_ret_mismatch(ret, site)) return; } while (0)
#define CALLI(target, ret, site) do { uint32_t _t = (target); PUSH32(ret); SHADOW_PUSH(ret); rt_call(_t); \
    rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0) && rt_ret_mismatch(ret, site)) return; } while (0)
/* The same in a function that calls the game's setjmp: `resume` jumps to
 * the place behind that call when the game's longjmp lands there. */
#define CALLR(fn, ret, site, resume) do { PUSH32(ret); SHADOW_PUSH(ret); fn(); rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0)) { resume \
        if (rt_ret_mismatch(ret, site)) return; } } while (0)
#define CALLIR(target, ret, site, resume) do { uint32_t _t = (target); PUSH32(ret); \
    SHADOW_PUSH(ret); rt_call(_t); rt_shadow_top--; \
    if (__builtin_expect(cpu.last_ret != (uint32_t)(ret), 0)) { resume \
        if (rt_ret_mismatch(ret, site)) return; } } while (0)
#define RET(n) do { cpu.last_ret = RD(ESP); ESP += 4 + (n); return; } while (0)

/* flags <-> eflags */
static inline uint32_t GET_EFLAGS(void) {
    return cpu.cf | 2 | (cpu.pf << 2) | (cpu.af << 4) | (cpu.zf << 6) | (cpu.sf << 7) |
           (cpu.ifl << 9) | (cpu.df << 10) | (cpu.of << 11);
}
static inline void SET_EFLAGS(uint32_t f) {
    cpu.cf = f & 1; cpu.pf = (f >> 2) & 1; cpu.af = (f >> 4) & 1; cpu.zf = (f >> 6) & 1;
    cpu.sf = (f >> 7) & 1; cpu.ifl = (f >> 9) & 1; cpu.df = (f >> 10) & 1; cpu.of = (f >> 11) & 1;
}

/* string instructions */
#define STR_STEP(sz) (cpu.df ? -(int32_t)(sz) : (int32_t)(sz))

#define DEF_MOVS(SFX, T, RD_, WR_, SZ) \
static inline void movs##SFX(uint32_t sb) { WR_(EDI + cpu.sbase[SEG_ES], RD_(ESI + sb)); \
    ESI += STR_STEP(SZ); EDI += STR_STEP(SZ); } \
static inline void rep_movs##SFX(uint32_t sb) { \
    uint32_t n = ECX; if (!n) return; \
    uint32_t d = EDI + cpu.sbase[SEG_ES], s = ESI + sb; \
    if (!cpu.df && (d >= s + n * (SZ) || d + n * (SZ) <= s)) { \
        memcpy(MEM + d, MEM + s, (size_t)n * (SZ)); ESI += n * (SZ); EDI += n * (SZ); ECX = 0; return; } \
    while (ECX) { movs##SFX(sb); ECX--; } }
DEF_MOVS(b, uint8_t, RB, WB, 1)
DEF_MOVS(w, uint16_t, RW, WW, 2)
DEF_MOVS(d, uint32_t, RD, WD, 4)

static inline void stosb(void) { WB(EDI + cpu.sbase[SEG_ES], AL); EDI += STR_STEP(1); }
static inline void stosw(void) { WW(EDI + cpu.sbase[SEG_ES], AX); EDI += STR_STEP(2); }
static inline void stosd(void) { WD(EDI + cpu.sbase[SEG_ES], EAX); EDI += STR_STEP(4); }
static inline void rep_stosb(void) {
    uint32_t n = ECX; if (!n) return;
    if (!cpu.df) { memset(MEM + EDI + cpu.sbase[SEG_ES], AL, n); EDI += n; ECX = 0; return; }
    while (ECX) { stosb(); ECX--; }
}
static inline void rep_stosw(void) { while (ECX) { stosw(); ECX--; } }
static inline void rep_stosd(void) {
    uint32_t n = ECX; if (!n) return;
    if (!cpu.df) { uint32_t d = EDI + cpu.sbase[SEG_ES], v = EAX;
        for (uint32_t i = 0; i < n; i++) WD(d + 4 * i, v);
        EDI += 4 * n; ECX = 0; return; }
    while (ECX) { stosd(); ECX--; }
}
static inline void lodsb(uint32_t sb) { AL = RB(ESI + sb); ESI += STR_STEP(1); }
static inline void lodsw(uint32_t sb) { AX = RW(ESI + sb); ESI += STR_STEP(2); }
static inline void lodsd(uint32_t sb) { EAX = RD(ESI + sb); ESI += STR_STEP(4); }
static inline void rep_lodsb(uint32_t sb) { while (ECX) { lodsb(sb); ECX--; } }
static inline void rep_lodsw(uint32_t sb) { while (ECX) { lodsw(sb); ECX--; } }
static inline void rep_lodsd(uint32_t sb) { while (ECX) { lodsd(sb); ECX--; } }

/* compare a - b and set all flags (size in bits) */
static inline void FLAGS_SUB(uint32_t a, uint32_t b, int bits) {
    uint32_t mask = bits == 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
    uint32_t r = (a - b) & mask;
    cpu.cf = (a & mask) < (b & mask);
    cpu.zf = r == 0;
    cpu.sf = (r >> (bits - 1)) & 1;
    cpu.of = (((a ^ b) & (a ^ r)) >> (bits - 1)) & 1;
    cpu.pf = PARITY(r);
    cpu.af = ((a ^ b ^ r) >> 4) & 1;
}

#define DEF_SCAS(SFX, RD_, REG, SZ, BITS) \
static inline void scas##SFX(void) { FLAGS_SUB(REG, RD_(EDI + cpu.sbase[SEG_ES]), BITS); EDI += STR_STEP(SZ); } \
static inline void repe_scas##SFX(void) { while (ECX) { scas##SFX(); ECX--; if (!cpu.zf) break; } } \
static inline void repne_scas##SFX(void) { while (ECX) { scas##SFX(); ECX--; if (cpu.zf) break; } }
DEF_SCAS(b, RB, AL, 1, 8)
DEF_SCAS(w, RW, AX, 2, 16)
DEF_SCAS(d, RD, EAX, 4, 32)

#define DEF_CMPS(SFX, RD_, SZ, BITS) \
static inline void cmps##SFX(uint32_t sb) { FLAGS_SUB(RD_(ESI + sb), RD_(EDI + cpu.sbase[SEG_ES]), BITS); \
    ESI += STR_STEP(SZ); EDI += STR_STEP(SZ); } \
static inline void repe_cmps##SFX(uint32_t sb) { while (ECX) { cmps##SFX(sb); ECX--; if (!cpu.zf) break; } } \
static inline void repne_cmps##SFX(uint32_t sb) { while (ECX) { cmps##SFX(sb); ECX--; if (cpu.zf) break; } }
DEF_CMPS(b, RB, 1, 8)
DEF_CMPS(w, RW, 2, 16)
DEF_CMPS(d, RD, 4, 32)

/* rotate through carry (rare, so kept simple) */
static inline uint32_t RCL(uint32_t v, uint32_t cnt, int bits) {
    cnt &= 31;
    if (bits == 8) cnt %= 9; else if (bits == 16) cnt %= 17;
    uint32_t mask = bits == 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t c = (v >> (bits - 1)) & 1;
        v = ((v << 1) | cpu.cf) & mask;
        cpu.cf = c;
    }
    if (cnt) cpu.of = ((v >> (bits - 1)) & 1) ^ cpu.cf;
    return v;
}
static inline uint32_t RCR(uint32_t v, uint32_t cnt, int bits) {
    cnt &= 31;
    if (bits == 8) cnt %= 9; else if (bits == 16) cnt %= 17;
    uint32_t mask = bits == 32 ? 0xFFFFFFFFu : ((1u << bits) - 1);
    if (cnt) cpu.of = ((v >> (bits - 1)) & 1) ^ cpu.cf;
    for (uint32_t i = 0; i < cnt; i++) {
        uint32_t c = v & 1;
        v = ((v >> 1) | (cpu.cf << (bits - 1))) & mask;
        cpu.cf = c;
    }
    return v;
}

#include "fpu.h"

#endif
