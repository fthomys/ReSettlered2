/* Indirect control flow, software interrupts, port I/O routing and the
 * error paths the translated code can take. */
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "host.h"
#include "module.h"
#include "rt.h"

/* Direct-mapped lookup from guest address to translated function, built
 * from the sorted function table at startup. */
static GuestFn *fn_map;
static uint32_t fn_lo, fn_hi;

void dispatch_init(void)
{
    fn_lo = game->funcs[0].addr;
    fn_hi = game->funcs[game->func_count - 1].addr + 1;
    fn_map = calloc(fn_hi - fn_lo, sizeof *fn_map);
    for (unsigned i = 0; i < game->func_count; i++)
        fn_map[game->funcs[i].addr - fn_lo] = game->funcs[i].fn;
}

GuestFn find_guest_fn(uint32_t addr)
{
    if (addr < fn_lo || addr >= fn_hi)
        return NULL;
    return fn_map[addr - fn_lo];
}

/* Pop an interrupt frame the way iretd does. DOS and DPMI services that
 * answer in CF and ZF put them into the flags on the stack (or return
 * with retf 2), so with result set those two come from the service and
 * the rest from the frame. */
static void emulate_iret(bool result)
{
    cpu.last_ret = POP32();
    (void)POP32();
    uint32_t fl = POP32();
    if (result)
        fl = (fl & ~0x41u) | cpu.cf | (uint32_t)cpu.zf << 6;
    SET_EFLAGS(fl);
}

static bool hle_interrupt(int n);

#define MAGIC_CB_BASE (MAGIC_BASE + 0x1800u)
#define MAGIC_CB_MAX  16
static GuestFn magic_cbs[MAGIC_CB_MAX];
static int magic_cb_count;

uint32_t rt_register_cb(GuestFn fn)
{
    for (int i = 0; i < magic_cb_count; i++)
        if (magic_cbs[i] == fn)
            return MAGIC_CB_BASE + (uint32_t)i * 16u;
    if (magic_cb_count >= MAGIC_CB_MAX)
        fatal("too many runtime callbacks");
    int idx = magic_cb_count++;
    magic_cbs[idx] = fn;
    return MAGIC_CB_BASE + (uint32_t)idx * 16u;
}

/* The game chained to (or called) the previous handler of a vector that
 * nobody but the runtime owns. */
static void magic_call(uint32_t t)
{
    if (t < MAGIC_ISR(256)) {
        int n = (t - MAGIC_BASE) / 16;
        emulate_iret(hle_interrupt(n));
        return;
    }
    if (t >= MAGIC_CB_BASE && t < MAGIC_CB_BASE + (uint32_t)magic_cb_count * 16u &&
        ((t - MAGIC_CB_BASE) & 15u) == 0) {
        magic_cbs[(t - MAGIC_CB_BASE) / 16u]();
        return;
    }
    fatal("call to unknown runtime address %#x", t);
}

void rt_call(uint32_t t)
{
    GuestFn f = find_guest_fn(t);
    if (f) {
        f();
        return;
    }
    if (t >= MAGIC_BASE && t < MAGIC_END) {
        magic_call(t);
        return;
    }
    fatal("indirect call to untranslated address %#x (return address %#x); "
          "add it to extra_entries in the config", t, RD(ESP));
}

void rt_jump(uint32_t t)
{
    GuestFn f = find_guest_fn(t);
    if (f) {
        f();
        return;
    }
    if (t >= MAGIC_BASE && t < MAGIC_END) {
        magic_call(t);
        return;
    }
    fatal("indirect jump to untranslated address %#x", t);
}

static void magic_call(uint32_t t);

uint32_t rt_shadow[SHADOW_MAX];
uint32_t rt_shadow_top;

void rt_bad_ret(uint32_t expected, uint32_t site)
{
    if (rt_shadow_top >= SHADOW_MAX)
        fatal("guest call depth exceeds %u", SHADOW_MAX);
    fatal("call at %#x returned to %#x instead of %#x (guest stack out of sync)",
          site, cpu.last_ret, expected);
}

int rt_ret_mismatch(uint32_t expected, uint32_t site)
{
    for (;;) {
        uint32_t got = cpu.last_ret;
        if (got == expected)
            return 0;
        /* an outer frame's return address: unwind the host stack to it */
        for (uint32_t i = rt_shadow_top; i-- > 0;)
            if (rt_shadow[i] == got)
                return 1;
        /* The game's longjmp, from its error handling: the place behind a
         * setjmp call. The function that made that call checks for it
         * after each of its calls (CALLR), so unwinding to it works the
         * same way. */
        for (unsigned i = 0; i < game->resume_count; i++)
            if (game->resume[i] == got) {
                DEBUG("longjmp from the call at %#x to %#x", site, got);
                return 1;
            }
        /* retf/ret into a vector's previous handler (interrupt chaining) */
        if (got >= MAGIC_BASE && got < MAGIC_END) {
            magic_call(got);
            continue;
        }
        GuestFn f = find_guest_fn(got);
        if (!f)
            rt_bad_ret(expected, site);
        TRACE("ret at call %#x continues at %#x", site, got);
        SHADOW_PUSH(expected);
        f();
        rt_shadow_top--;
    }
}

void rt_bad_jump(uint32_t site, uint32_t target)
{
    fatal("jump table at %#x selected unknown target %#x", site, target);
}

void rt_unimpl(uint32_t site, const char *text)
{
    fatal("untranslated instruction at %#x: %s", site, text);
}

void rt_fallthrough(uint32_t site)
{
    fatal("execution reached undecoded code at %#x", site);
}

void rt_div0(uint32_t site)
{
    fatal("divide error at %#x", site);
}

void rt_ds_warning(uint32_t site)
{
    static uint32_t seen[64];
    for (int i = 0; i < 64; i++) {
        if (seen[i] == site)
            return;
        if (!seen[i]) {
            seen[i] = site;
            break;
        }
    }
    WARN("call at %#x made while DS has a non-zero base (%#x)", site, cpu.sbase[SEG_DS]);
}

void rt_cli(void) { cpu.ifl = 0; }

void rt_sti(void)
{
    cpu.ifl = 1;
    IRQ_CHECK();
}

void rt_hlt(void)
{
    while (!rt_irq_pending)
        host_sleep_us(200);
    rt_service_irq();
}

uint32_t rt_special(uint32_t site, const char *what, uint32_t arg)
{
    if (!strcmp(what, "smsw"))
        return 0x0011;      /* PE and ET set, as under a DPMI host */
    if (!strcmp(what, "lsl"))
        return 0xFFFFFFFF;
    if (!strcmp(what, "lar"))
        return 0x00CFF300;
    if (!strcmp(what, "verr") || !strcmp(what, "verw")) {
        cpu.zf = arg != 0;
        return 0;
    }
    if (!strcmp(what, "sldt") || !strcmp(what, "str"))
        return 0;
    WARN("privileged/special instruction %s at %#x ignored", what, site);
    return 0;
}

/* Run guest code that was entered with return address `ret` already on
 * the guest stack, resolving chained returns the same way CALL does. */
void guest_call_checked(uint32_t target, uint32_t ret)
{
    SHADOW_PUSH(ret);
    rt_call(target);
    rt_shadow_top--;
    if (cpu.last_ret != ret && rt_ret_mismatch(ret, 0))
        fatal("code called from the runtime at %#x unwound past it (returned to %#x)",
              target, cpu.last_ret);
}

/* Registers <-> service view */
static void regs_from_cpu(Regs *r)
{
    r->eax = EAX; r->ebx = EBX; r->ecx = ECX; r->edx = EDX;
    r->esi = ESI; r->edi = EDI; r->ebp = EBP;
    r->es = cpu.sreg[SEG_ES]; r->ds = cpu.sreg[SEG_DS];
    r->fs = cpu.sreg[SEG_FS]; r->gs = cpu.sreg[SEG_GS];
    r->cf = cpu.cf; r->zf = cpu.zf;
    r->rm = false;
}

static void regs_to_cpu(const Regs *r)
{
    EAX = r->eax; EBX = r->ebx; ECX = r->ecx; EDX = r->edx;
    ESI = r->esi; EDI = r->edi; EBP = r->ebp;
    if (r->es != cpu.sreg[SEG_ES]) rt_load_seg(SEG_ES, r->es);
    if (r->fs != cpu.sreg[SEG_FS]) rt_load_seg(SEG_FS, r->fs);
    if (r->gs != cpu.sreg[SEG_GS]) rt_load_seg(SEG_GS, r->gs);
    cpu.cf = r->cf & 1; cpu.zf = r->zf & 1;
}

uint32_t regs_lin(const Regs *r, uint16_t seg, uint32_t off)
{
    if (r->rm)
        return ((uint32_t)seg << 4) + (off & 0xFFFF);
    return sel_base(seg) + off;
}

void hle_service(int n, Regs *r)
{
    switch (n) {
    case 0x10: video_int10(r); break;
    case 0x16: input_int16(r); break;
    case 0x21: dos_int21(r); break;
    case 0x2F: dos_int2f(r); break;
    case 0x33: input_int33(r); break;
    case 0x66: sound_int66(r); break;
    case 0x1A: {
        /* BIOS time of day: ticks since midnight */
        time_t now = time(NULL);
        struct tm tm;
        localtime_r(&now, &tm);
        uint32_t secs = tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec;
        uint32_t ticks = (uint32_t)(secs * 18.2065);
        if (R_AH(r) == 0) {
            set_cx(r, ticks >> 16);
            set_dx(r, ticks & 0xFFFF);
            set_al(r, 0);
        }
        break;
    }
    default:
        WARN("unhandled interrupt %#x (ax=%04x)", n, R_AX(r));
        r->cf = 1;
        break;
    }
}

/* Real-mode code: the recompiled FM drivers. Their stack is 4 KB of
 * upper memory next to the sound tables in sound.c. */
#define RM_STACK_SEG 0xC900u
#define RM_STACK_TOP 0x1000u

void rt_int_rm(uint32_t n)
{
    Regs r;
    regs_from_cpu(&r);
    r.rm = true;
    hle_service((int)(n & 0xFF), &r);
    EAX = r.eax; EBX = r.ebx; ECX = r.ecx; EDX = r.edx;
    ESI = r.esi; EDI = r.edi; EBP = r.ebp;
    rm_load_seg(SEG_ES, r.es);
    rm_load_seg(SEG_DS, r.ds);
    cpu.cf = r.cf & 1;
    cpu.zf = r.zf & 1;
}

void rm_driver_call(const RmDriver *drv, uint16_t seg, Regs *r)
{
    CPU saved = cpu;
    EAX = r->eax; EBX = r->ebx; ECX = r->ecx; EDX = r->edx;
    ESI = r->esi; EDI = r->edi; EBP = r->ebp;
    rm_load_seg(SEG_ES, r->es);
    rm_load_seg(SEG_DS, r->ds);
    rm_load_seg(SEG_FS, r->fs);
    rm_load_seg(SEG_GS, r->gs);
    rm_load_seg(SEG_CS, seg);
    rm_load_seg(SEG_SS, RM_STACK_SEG);
    ESP = RM_STACK_TOP;
    cpu.cf = r->cf & 1;
    cpu.zf = r->zf & 1;
    /* the frame of an int instruction, returning to offset FFFFh */
    RPUSH16((uint16_t)GET_EFLAGS());
    RPUSH16(seg);
    RPUSH16(0xFFFF);
    cpu.ifl = 0;
    SHADOW_PUSH(0xFFFF);
    in_isr++;
    drv->dispatch(drv->isr);
    in_isr--;
    rt_shadow_top--;
    if (cpu.last_ret != 0xFFFF)
        fatal("%s returned to %04x:%04x instead of the caller", drv->file, cpu.sreg[SEG_CS],
              cpu.last_ret);
    r->eax = EAX; r->ebx = EBX; r->ecx = ECX; r->edx = EDX;
    r->esi = ESI; r->edi = EDI; r->ebp = EBP;
    r->es = cpu.sreg[SEG_ES];
    r->ds = cpu.sreg[SEG_DS];
    r->cf = cpu.cf;
    r->zf = cpu.zf;
    cpu = saved;
}

/* Default behaviour of a vector when no guest handler is installed, also
 * reached when the game chains to it; true when it was a service whose
 * answer is in CF and ZF, false for hardware interrupts and the handlers
 * that return nothing. */
static bool hle_interrupt(int n)
{
    switch (n) {
    case 0x08: {
        uint32_t t = RD(BDA_BASE + 0x6C) + 1;
        if (t >= 0x1800B0) {
            t = 0;
            WB(BDA_BASE + 0x70, 1);
        }
        WD(BDA_BASE + 0x6C, t);
        if (pm_vector_hooked(0x1C))
            rt_int(0x1C);
        return false;
    }
    case 0x09:
        (void)kbd_port_in(0x60);
        return false;
    case 0x1C: case 0x23: case 0x24: case 0x1B:
        return false;
    case 0x31:
        dpmi_int31();
        return true;
    default:
        if (n >= 0x08 && n <= 0x0F)
            return false;
        if (n >= 0x70 && n <= 0x77)
            return false;
        Regs r;
        regs_from_cpu(&r);
        hle_service(n, &r);
        regs_to_cpu(&r);
        return true;
    }
}

void rt_int(uint32_t n)
{
    n &= 0xFF;
    if (pm_vector_hooked(n)) {
        uint16_t sel;
        uint32_t h = pm_vector_get(n, &sel);
        uint32_t ret = MAGIC_BASE - 16;
        PUSH32(GET_EFLAGS());
        PUSH32(cpu.sreg[SEG_CS]);
        PUSH32(ret);
        cpu.ifl = 0;
        guest_call_checked(h, ret);
        return;
    }
    if (n == 0x31) {
        dpmi_int31();
        return;
    }
    Regs r;
    regs_from_cpu(&r);
    hle_service(n, &r);
    regs_to_cpu(&r);
}

/* Hardware interrupt delivery: the handler sees an ordinary interrupt
 * frame and every register is restored afterwards, as on real hardware. */
void call_guest_isr(uint32_t handler)
{
    CPU saved = cpu;
    uint32_t ret = MAGIC_BASE - 32;
    PUSH32(GET_EFLAGS());
    PUSH32(cpu.sreg[SEG_CS]);
    PUSH32(ret);
    cpu.ifl = 0;
    in_isr++;
    guest_call_checked(handler, ret);
    in_isr--;
    cpu = saved;
}

/* Port I/O */
static void port_unknown(uint16_t port, bool out, uint32_t v)
{
    static uint16_t seen[256];
    static int n;
    for (int i = 0; i < n; i++)
        if (seen[i] == port)
            return;
    if (n < 256)
        seen[n++] = port;
    WARN("unhandled port %s %#x (value %#x)", out ? "write" : "read", port, v);
}

uint8_t rt_in8(uint16_t port)
{
    uint8_t v;
    if ((port >= 0x3B0 && port <= 0x3DF))
        return video_port_in(port);
    if (port == 0x60 || port == 0x61 || port == 0x64)
        return kbd_port_in(port);
    if (port >= 0x40 && port <= 0x43)
        return pit_port_in(port);
    if (port == 0x20 || port == 0x21 || port == 0xA0 || port == 0xA1)
        return pic_port_in(port);
    if (opl_port_in(port, &v))
        return v;
    port_unknown(port, false, 0);
    return 0xFF;
}

uint16_t rt_in16(uint16_t port)
{
    return rt_in8(port) | (rt_in8(port + 1) << 8);
}

uint32_t rt_in32(uint16_t port)
{
    return rt_in16(port) | ((uint32_t)rt_in16(port + 2) << 16);
}

void rt_out8(uint16_t port, uint8_t v)
{
    if (port >= 0x3B0 && port <= 0x3DF)
        video_port_out(port, v);
    else if (port == 0x60 || port == 0x61 || port == 0x64)
        kbd_port_out(port, v);
    else if (port >= 0x40 && port <= 0x43)
        pit_port_out(port, v);
    else if (port == 0x20 || port == 0x21 || port == 0xA0 || port == 0xA1)
        pic_port_out(port, v);
    else if (port == 0x70 || port == 0x80)
        ;
    else if (!opl_port_out(port, v))
        port_unknown(port, true, v);
}

void rt_out16(uint16_t port, uint16_t v)
{
    rt_out8(port, v & 0xFF);
    rt_out8(port + 1, v >> 8);
}

void rt_out32(uint16_t port, uint32_t v)
{
    rt_out16(port, v & 0xFFFF);
    rt_out16(port + 2, v >> 16);
}
