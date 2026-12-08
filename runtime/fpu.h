/* x87 FPU model for translated code. Registers are fpreg (cpu.h): the
 * guest's own 80-bit format on x86-64 Linux and macOS, so precision is
 * identical there, and double elsewhere, where 80-bit memory operands are
 * converted. The game uses little floating point and does not notice. */
#ifndef S2R_FPU_H
#define S2R_FPU_H

#include <math.h>

/* the maths function for fpreg: floorl or floor */
#ifdef FPREG_80
#define F_(f) f##l
#else
#define F_(f) f
#endif

#define ST(i) cpu.st[(cpu.ftop + (i)) & 7]

#define FSW_C0 0x0100
#define FSW_C1 0x0200
#define FSW_C2 0x0400
#define FSW_C3 0x4000

static inline void FPUSH(fpreg v) { cpu.ftop = (cpu.ftop - 1) & 7; cpu.st[cpu.ftop] = v; }
static inline void FPOP(void) { cpu.ftop = (cpu.ftop + 1) & 7; }

static inline fpreg FLD32(uint32_t a) { return (fpreg)*(f32u *)(MEM + a); }
static inline fpreg FLD64(uint32_t a) { return (fpreg)*(f64u *)(MEM + a); }
#ifdef FPREG_80
static inline fpreg FLD80(uint32_t a) { fpreg v = 0; memcpy(&v, MEM + a, 10); return v; }
#else
/* 64-bit mantissa with an explicit integer bit, then sign and 15-bit
 * exponent (bias 16383) */
static inline fpreg FLD80(uint32_t a) {
    uint64_t m; uint16_t se;
    memcpy(&m, MEM + a, 8); memcpy(&se, MEM + a + 8, 2);
    int e = se & 0x7fff;
    double v;
    if (e == 0x7fff) v = (m << 1) ? NAN : INFINITY;
    else v = ldexp((double)m, (e ? e : 1) - 16383 - 63);
    return (se & 0x8000) ? -v : v;
}
#endif
static inline void FST32(uint32_t a, fpreg v) { *(f32u *)(MEM + a) = (float)v; }
static inline void FST64(uint32_t a, fpreg v) { *(f64u *)(MEM + a) = (double)v; }
#ifdef FPREG_80
static inline void FST80(uint32_t a, fpreg v) { memcpy(MEM + a, &v, 10); }
#else
static inline void FST80(uint32_t a, fpreg v) {
    uint64_t m = 0;
    uint16_t se = signbit(v) ? 0x8000 : 0;
    if (isnan(v)) { se |= 0x7fff; m = 0xC000000000000000ull; }
    else if (isinf(v)) { se |= 0x7fff; m = 1ull << 63; }
    else if (v != 0) {
        int e;
        double f = frexp(fabs((double)v), &e);   /* [0.5, 1) * 2^e */
        m = (uint64_t)ldexp(f, 64);
        se |= e - 1 + 16383;
    }
    memcpy(MEM + a, &m, 8); memcpy(MEM + a + 8, &se, 2);
}
#endif

static inline fpreg FROUND(fpreg v) {
    switch ((cpu.fcw >> 10) & 3) {
    case 0: return F_(nearbyint)(v);
    case 1: return F_(floor)(v);
    case 2: return F_(ceil)(v);
    default: return F_(trunc)(v);
    }
}
static inline int16_t FIST16(fpreg v) {
    v = FROUND(v);
    return (v >= (fpreg)-32768.0L && v <= (fpreg)32767.0L) ? (int16_t)v : (int16_t)0x8000;
}
static inline int32_t FIST32(fpreg v) {
    v = FROUND(v);
    return (v >= (fpreg)-2147483648.0L && v <= (fpreg)2147483647.0L) ? (int32_t)v : (int32_t)0x80000000u;
}
static inline int64_t FIST64(fpreg v) {
    v = FROUND(v);
    return (v >= (fpreg)-9223372036854775808.0L && v < (fpreg)9223372036854775808.0L) ? (int64_t)v
                                                                                       : (int64_t)0x8000000000000000ull;
}

static inline void FCOM(fpreg a, fpreg b) {
    cpu.fsw &= ~(FSW_C0 | FSW_C1 | FSW_C2 | FSW_C3);
    if (isnan(a) || isnan(b)) cpu.fsw |= FSW_C0 | FSW_C2 | FSW_C3;
    else if (a < b) cpu.fsw |= FSW_C0;
    else if (a == b) cpu.fsw |= FSW_C3;
}
/* fcomi-style: compare straight into EFLAGS */
static inline void FCOMI(fpreg a, fpreg b) {
    cpu.of = cpu.sf = cpu.af = 0;
    if (isnan(a) || isnan(b)) { cpu.zf = cpu.pf = cpu.cf = 1; }
    else { cpu.zf = a == b; cpu.pf = 0; cpu.cf = a < b; }
}
static inline uint16_t FSTSW(void) { return (cpu.fsw & ~0x3800) | ((cpu.ftop & 7) << 11); }

static inline void FXAM(void) {
    fpreg v = ST(0);
    cpu.fsw &= ~(FSW_C0 | FSW_C1 | FSW_C2 | FSW_C3);
    if (signbit(v)) cpu.fsw |= FSW_C1;
    if (isnan(v)) cpu.fsw |= FSW_C0;
    else if (isinf(v)) cpu.fsw |= FSW_C0 | FSW_C2;
    else if (v == 0) cpu.fsw |= FSW_C3;
    else if (fpclassify(v) == FP_SUBNORMAL) cpu.fsw |= FSW_C2 | FSW_C3;
    else cpu.fsw |= FSW_C2;
}

static inline void FPREM(void) {
    fpreg a = ST(0), b = ST(1);
    fpreg q = F_(trunc)(a / b);
    ST(0) = a - q * b;
    cpu.fsw &= ~(FSW_C0 | FSW_C1 | FSW_C2 | FSW_C3);
    long long iq = (long long)F_(fabs)(q);
    if (iq & 1) cpu.fsw |= FSW_C1;
    if (iq & 2) cpu.fsw |= FSW_C3;
    if (iq & 4) cpu.fsw |= FSW_C0;
}

static inline void FNINIT(void) {
    cpu.fcw = 0x037F; cpu.fsw = 0; cpu.ftw = 0xFFFF; cpu.ftop = 0;
}

/* fnstenv/fnsave layouts (32-bit protected mode) */
static inline void FNSTENV(uint32_t a) {
    WD(a + 0, cpu.fcw); WD(a + 4, FSTSW()); WD(a + 8, cpu.ftw);
    WD(a + 12, 0); WD(a + 16, 0); WD(a + 20, 0); WD(a + 24, 0);
}
static inline void FLDENV(uint32_t a) {
    cpu.fcw = RW(a + 0); cpu.fsw = RW(a + 4); cpu.ftop = (cpu.fsw >> 11) & 7; cpu.ftw = RW(a + 8);
}
static inline void FNSAVE(uint32_t a) {
    FNSTENV(a);
    for (int i = 0; i < 8; i++) FST80(a + 28 + 10 * i, ST(i));
    FNINIT();
}
static inline void FRSTOR(uint32_t a) {
    FLDENV(a);
    for (int i = 0; i < 8; i++) ST(i) = FLD80(a + 28 + 10 * i);
}

#endif
