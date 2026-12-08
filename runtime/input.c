/* Keyboard controller, BIOS keyboard (int 16h) and mouse driver (int 33h).
 *
 * The platform thread queues events; the guest thread drains the queue in
 * input_service() and turns them into IRQ1 deliveries and mouse driver
 * state, exactly where a hardware interrupt could have arrived. */
#include <string.h>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_mutex.h>

#include "module.h"
#include "patchlist.h"
#include "rt.h"

#define QSIZE 256

typedef struct {
    int kind;                   /* 0 key, 1 mouse absolute */
    int a, b, c;
} Event;

static SDL_Mutex *qlock;
static Event queue[QSIZE];
static int qhead, qtail;

static uint8_t port60;
static uint8_t port61;

/* BIOS keyboard buffer for int 16h, filled by the default IRQ1 path */
static uint16_t biosbuf[32];
static int bhead, btail;
static bool shift_down, ctrl_down, alt_down, e0_prefix;

/* mouse driver state */
static int mx, my, mbuttons;
static int mx_min = 0, mx_max = 639, my_min = 0, my_max = 199;
static int mickey_x, mickey_y;
static int press_count[3], release_count[3];
static int press_x[3], press_y[3], release_x[3], release_y[3];
static uint16_t cb_mask;
static uint16_t cb_sel;
static uint32_t cb_off;
static int cursor_shown = -1;

void input_init(void)
{
    qlock = SDL_CreateMutex();
    if (!qlock)
        fatal("cannot create the input queue lock: %s", SDL_GetError());
}

/* Motion with the same buttons as the event still waiting before it is
 * merged into that one: the guest thread drains the queue only between
 * interrupts, and while it is busy (loading, a long ISR) a fast mouse
 * filled all 256 slots, so a key or button release that came next was
 * dropped and stayed down in the game. The game gets the same movement,
 * since it measures from the last position it took in. */
static void qpush(Event e)
{
    SDL_LockMutex(qlock);
    int last = (qtail + QSIZE - 1) % QSIZE;
    int n = (qtail + 1) % QSIZE;
    if (qtail != qhead && e.kind != 0 && queue[last].kind == e.kind && queue[last].c == e.c) {
        if (e.kind == 1) {
            queue[last].a = e.a;
            queue[last].b = e.b;
        } else {
            queue[last].a += e.a;
            queue[last].b += e.b;
        }
    } else if (n != qhead) {
        queue[qtail] = e;
        qtail = n;
    } else {
        WARN("input queue full, an event was dropped");
    }
    SDL_UnlockMutex(qlock);
    rt_irq_pending = 1;
}

/* Keys held on the host by scancode (0x100 marks the E0 prefix), for
 * patches that act while a key is down. Written by the window thread. */
static uint8_t held[0x200];

void input_push_key(int scancode, bool down)
{
    __atomic_store_n(&held[scancode & 0x1ff], down, __ATOMIC_RELAXED);
    qpush((Event){0, scancode, down, 0});
}

bool input_key_held(int scancode)
{
    return __atomic_load_n(&held[scancode & 0x1ff], __ATOMIC_RELAXED);
}

/* Buttons as the game last saw them (bit 0 left, 1 right, 2 middle);
 * guest thread only */
int input_mouse_buttons(void)
{
    return mbuttons;
}

/* The host pointer in screen pixels as the guest thread last took it in,
 * -1 before the first event. While the right button holds the pointer
 * captured, relative motion moves it on, past the screen edge as well;
 * last_rel says so, and the first absolute event after the capture then
 * moves the game by nothing. */
static int last_px = -1, last_py = -1;
static bool last_rel;

int input_host_pointer(int *x, int *y)
{
    if (last_px < 0)
        return 0;
    *x = last_px;
    *y = last_py;
    return 1;
}

bool input_drag_board(void)
{
    return patch_get(P_DRAG_BOARD) != 0;
}

void input_push_mouse(int x, int y, int buttons)
{
    qpush((Event){1, x, y, buttons});
}

int input_game_pointer(int *x, int *y)
{
    if (!game->mouse_xy)
        return 0;
    *x = (int16_t)RW(game->mouse_xy);
    *y = (int16_t)RW(game->mouse_xy + 2);
    return 1;
}

void input_push_mouse_rel(int dx, int dy, int buttons)
{
    qpush((Event){2, dx, dy, buttons});
}

static bool qpop(Event *e)
{
    bool ok = false;
    SDL_LockMutex(qlock);
    if (qhead != qtail) {
        *e = queue[qhead];
        qhead = (qhead + 1) % QSIZE;
        ok = true;
    }
    SDL_UnlockMutex(qlock);
    return ok;
}

/* scancode set 1 to ASCII, US layout, for the BIOS buffer only */
static const char ascii_lo[128] =
    "\0\x1b" "1234567890-=\b\tqwertyuiop[]\r\0asdfghjkl;'`\0\\zxcvbnm,./\0*\0 ";
static const char ascii_hi[128] =
    "\0\x1b" "!@#$%^&*()_+\b\tQWERTYUIOP{}\r\0ASDFGHJKL:\"~\0|ZXCVBNM<>?\0*\0 ";

static void bios_key(uint8_t sc)
{
    if (sc == 0xE0) {
        e0_prefix = true;
        return;
    }
    bool up = sc & 0x80;
    uint8_t code = sc & 0x7F;
    if (code == 0x2A || code == 0x36)
        shift_down = !up;
    else if (code == 0x1D)
        ctrl_down = !up;
    else if (code == 0x38)
        alt_down = !up;
    else if (!up) {
        char c = e0_prefix ? 0 : (shift_down ? ascii_hi : ascii_lo)[code];
        int n = (btail + 1) % 32;
        if (n != bhead) {
            biosbuf[btail] = (uint16_t)((code << 8) | (uint8_t)c);
            btail = n;
        }
    }
    e0_prefix = false;
    uint8_t flags = (shift_down ? 3 : 0) | (ctrl_down ? 4 : 0) | (alt_down ? 8 : 0);
    WB(BDA_BASE + 0x17, flags);
}

static void deliver_scancode(uint8_t sc)
{
    port60 = sc;
    if (pm_vector_hooked(9)) {
        uint16_t sel;
        call_guest_isr(pm_vector_get(9, &sel));
    } else {
        bios_key(sc);
    }
}

static void mouse_callback(uint16_t cond)
{
    if (!(cb_mask & cond) || !cb_off)
        return;
    CPU saved = cpu;
    uint32_t ret = MAGIC_BASE - 48;
    EAX = cond;
    EBX = (uint32_t)mbuttons;
    ECX = (uint32_t)mx;
    EDX = (uint32_t)my;
    ESI = (uint32_t)(int16_t)mickey_x;
    EDI = (uint32_t)(int16_t)mickey_y;
    PUSH32(cpu.sreg[SEG_CS]);
    PUSH32(ret);
    in_isr++;
    guest_call_checked(cb_off, ret);
    in_isr--;
    cpu = saved;
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

int opt_scroll_speed = 100;
int input_drag_percent = 100;

/* The DOS mouse driver has no wheel; mods take the steps from here. */
static int wheel_steps;

void input_push_wheel(int steps)
{
    __atomic_add_fetch(&wheel_steps, steps, __ATOMIC_RELAXED);
}

int input_take_wheel(void)
{
    return __atomic_exchange_n(&wheel_steps, 0, __ATOMIC_RELAXED);
}

/* The game scrolls the map by a multiple of the mickeys while the right
 * button is held; --scroll-speed and input_drag_percent scale that motion.
 * Fractions carry over so slow movements still scroll. */
static void scale_drag(int *dx, int *dy, int percent)
{
    static int rx, ry;
    int sx = *dx * percent + rx, sy = *dy * percent + ry;
    *dx = sx / 100;
    *dy = sy / 100;
    rx = sx % 100;
    ry = sy % 100;
}

/* nx/ny: driver coordinates; dmx/dmy: raw motion in mickeys. */
static void mouse_update(int nx, int ny, int nb, int dmx, int dmy)
{
    int drag = opt_scroll_speed * input_drag_percent / 100;
    if (((mbuttons | nb) & 2) && drag != 100)
        scale_drag(&dmx, &dmy, drag);
    uint16_t cond = 0;
    if (nx != mx || ny != my || dmx || dmy)
        cond |= 1;
    for (int i = 0; i < 3; i++) {
        bool was = (mbuttons >> i) & 1, is = (nb >> i) & 1;
        if (is && !was) {
            cond |= (uint16_t)(2 << (2 * i));
            press_count[i]++;
            press_x[i] = nx;
            press_y[i] = ny;
        } else if (!is && was) {
            cond |= (uint16_t)(4 << (2 * i));
            release_count[i]++;
            release_x[i] = nx;
            release_y[i] = ny;
        }
    }
    mickey_x += dmx;
    mickey_y += dmy;
    mx = nx;
    my = ny;
    mbuttons = nb;
    if (cond)
        mouse_callback(cond);
}

void input_service(void)
{
    Event e;
    while (qpop(&e)) {
        if (e.kind == 0) {
            int sc = e.a;
            if (sc & 0x100)
                deliver_scancode(0xE0);
            deliver_scancode((uint8_t)((sc & 0x7F) | (e.b ? 0 : 0x80)));
        } else if (e.kind == 1) {
            /* Absolute pointer position in screen pixels. The game moves
             * its pointer one pixel per mickey. With no button held the
             * mickeys are the distance from the game's pointer to the host
             * pointer, which keeps both in the same place. While a button
             * is held the game may pin its pointer (right-drag scrolling),
             * so only the real movement is sent. */
            int w = mx_max - mx_min + 1, h = my_max - my_min + 1;
            int sw = video_width(), sh = video_height();
            int nx = mx_min + (sw > 0 ? e.a * w / sw : e.a);
            int ny = my_min + (sh > 0 ? e.b * h / sh : e.b);
            int dmx = last_px < 0 || last_rel ? 0 : e.a - last_px;
            int dmy = last_py < 0 || last_rel ? 0 : e.b - last_py;
            if (game->mouse_xy && !mbuttons && !e.c) {
                dmx = e.a - (int16_t)RW(game->mouse_xy);
                dmy = e.b - (int16_t)RW(game->mouse_xy + 2);
            }
            last_px = e.a;
            last_py = e.b;
            last_rel = false;
            mouse_update(clampi(nx, mx_min, mx_max), clampi(ny, my_min, my_max), e.c, dmx, dmy);
        } else {
            /* relative motion (pointer captured while dragging) */
            if (last_px >= 0) {
                last_px += e.a;
                last_py += e.b;
                last_rel = true;
            }
            mouse_update(clampi(mx + e.a, mx_min, mx_max), clampi(my + e.b, my_min, my_max), e.c, e.a, e.b);
        }
    }
}

uint8_t kbd_port_in(uint16_t port)
{
    if (port == 0x60)
        return port60;
    if (port == 0x61)
        return port61;
    return 0x1C;                    /* 0x64 status: input buffer empty */
}

void kbd_port_out(uint16_t port, uint8_t v)
{
    if (port == 0x61)
        port61 = v;
}

void input_int16(Regs *r)
{
    switch (R_AH(r)) {
    case 0x00: case 0x10:
        while (bhead == btail) {
            rt_irq_pending = 1;
            rt_service_irq();
            if (bhead == btail)
                rt_hlt();
        }
        set_ax(r, biosbuf[bhead]);
        bhead = (bhead + 1) % 32;
        break;
    case 0x01: case 0x11:
        if (bhead == btail) {
            r->zf = 1;
        } else {
            r->zf = 0;
            set_ax(r, biosbuf[bhead]);
        }
        break;
    case 0x02: case 0x12:
        set_al(r, RB(BDA_BASE + 0x17));
        break;
    default:
        break;
    }
}

void input_int33(Regs *r)
{
    uint16_t ax = R_AX(r);
    TRACE("int33 ax=%04x bx=%04x cx=%04x dx=%04x", ax, R_BX(r), R_CX(r), R_DX(r));
    switch (ax) {
    case 0x0000: case 0x0021:
        set_ax(r, 0xFFFF);
        set_bx(r, 2);
        cursor_shown = -1;
        cb_mask = 0;
        break;
    case 0x0001:
        if (cursor_shown < 0)
            cursor_shown++;
        break;
    case 0x0002:
        cursor_shown--;
        break;
    case 0x0003:
        set_bx(r, (uint16_t)mbuttons);
        set_cx(r, (uint16_t)mx);
        set_dx(r, (uint16_t)my);
        break;
    case 0x0004:
        mx = clampi((int16_t)R_CX(r), mx_min, mx_max);
        my = clampi((int16_t)R_DX(r), my_min, my_max);
        break;
    case 0x0005: {
        int b = R_BX(r) % 3;
        set_ax(r, (uint16_t)mbuttons);
        set_bx(r, (uint16_t)press_count[b]);
        set_cx(r, (uint16_t)press_x[b]);
        set_dx(r, (uint16_t)press_y[b]);
        press_count[b] = 0;
        break;
    }
    case 0x0006: {
        int b = R_BX(r) % 3;
        set_ax(r, (uint16_t)mbuttons);
        set_bx(r, (uint16_t)release_count[b]);
        set_cx(r, (uint16_t)release_x[b]);
        set_dx(r, (uint16_t)release_y[b]);
        release_count[b] = 0;
        break;
    }
    case 0x0007:
        mx_min = (int16_t)R_CX(r);
        mx_max = (int16_t)R_DX(r);
        if (mx_min > mx_max) { int t = mx_min; mx_min = mx_max; mx_max = t; }
        mx = clampi(mx, mx_min, mx_max);
        break;
    case 0x0008:
        my_min = (int16_t)R_CX(r);
        my_max = (int16_t)R_DX(r);
        if (my_min > my_max) { int t = my_min; my_min = my_max; my_max = t; }
        my = clampi(my, my_min, my_max);
        break;
    case 0x000B:
        set_cx(r, (uint16_t)mickey_x);
        set_dx(r, (uint16_t)mickey_y);
        mickey_x = mickey_y = 0;
        break;
    case 0x000C:
        cb_mask = R_CX(r);
        cb_sel = r->es;
        cb_off = r->edx;
        DEBUG("mouse event handler %04x:%08x mask %#x", cb_sel, cb_off, cb_mask);
        break;
    case 0x0014: {
        uint16_t om = cb_mask, os = cb_sel;
        uint32_t oo = cb_off;
        cb_mask = R_CX(r);
        cb_sel = r->es;
        cb_off = r->edx;
        set_cx(r, om);
        r->es = os;
        r->edx = oo;
        break;
    }
    case 0x000F: case 0x001A: case 0x001D: case 0x0013: case 0x000A: case 0x0010:
        break;
    case 0x001B:
        set_bx(r, 50); set_cx(r, 50); set_dx(r, 50);
        break;
    case 0x0024:
        set_bx(r, 0x0626);
        set_cx(r, 0x0400);          /* PS/2 mouse, no IRQ number */
        break;
    default:
        DEBUG("int 33h ax=%04x ignored", ax);
        break;
    }
}
