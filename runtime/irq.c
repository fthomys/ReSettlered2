/* PIT, PIC and interrupt delivery.
 *
 * A host thread keeps time at the rate the game programmed into PIT
 * channel 0 and only raises rt_irq_pending. The guest thread notices it at
 * the next loop back-edge (IRQ_CHECK) and runs the game's handler there,
 * so game code never runs on two threads at once. */
#include <stdatomic.h>

#include "host.h"
#include "rt.h"

#define PIT_HZ 1193182u

volatile int rt_irq_pending;
volatile int in_isr;

static atomic_uint pit_pending;
static atomic_uint pit_divisor = 65536;
static uint64_t pit_epoch_us;

/* PIT channel 0 programming state */
static int pit_access = 3, pit_lohi_flip, pit_read_flip;
static uint16_t pit_latch;
static bool pit_latched;
static uint16_t pit_new_div;

static uint8_t pic_mask[2];

static void *timer_thread(void *arg)
{
    (void)arg;
    uint64_t next = host_time_us();
    for (;;) {
        uint32_t div = atomic_load(&pit_divisor);
        uint64_t period = (uint64_t)div * 1000000u / PIT_HZ;
        if (period < 500)
            period = 500;
        next += period;
        uint64_t now = host_time_us();
        if (next + 100000 < now)     /* fell far behind (suspend): resync */
            next = now;
        host_sleep_until_us(next);
        atomic_fetch_add(&pit_pending, 1);
        rt_irq_pending = 1;
    }
    return NULL;
}

/* Wakes the guest regularly even when the PIT runs slowly, so frames get
 * presented and input gets delivered. */
static void *frame_thread(void *arg)
{
    (void)arg;
    for (;;) {
        host_sleep_us(4000);
        rt_irq_pending = 1;
    }
    return NULL;
}

void irq_init(void)
{
    pit_epoch_us = host_time_us();
    if (!host_thread(timer_thread, 1u << 20) || !host_thread(frame_thread, 1u << 20))
        fatal("cannot start timer threads");
}

/* The BIOS clock at 0x46C: 1800B0h ticks make a day, then it starts at 0
 * and the byte at 0x470 says midnight passed */
void bios_tick(void)
{
    uint32_t t = RD(BDA_BASE + 0x6C) + 1;
    if (t >= 0x1800B0) {
        t = 0;
        WB(BDA_BASE + 0x70, 1);
    }
    WD(BDA_BASE + 0x6C, t);
}

static void deliver(int irq)
{
    int vec = irq < 8 ? 8 + irq : 0x70 + irq - 8;
    if ((pic_mask[irq >> 3] >> (irq & 7)) & 1)
        return;
    if (pm_vector_hooked(vec)) {
        uint16_t sel;
        call_guest_isr(pm_vector_get(vec, &sel));
    } else if (vec == 8) {
        /* the BIOS tick, then the user timer hook int 1Ch */
        bios_tick();
        if (pm_vector_hooked(0x1C)) {
            uint16_t sel;
            call_guest_isr(pm_vector_get(0x1C, &sel));
        }
    }
}

static atomic_int paused;      /* the RT_PAUSE_* that hold */

void rt_pause(int why, bool on)
{
    int old = on ? atomic_fetch_or(&paused, why) : atomic_fetch_and(&paused, ~why);
    if (((old & why) != 0) != on)
        INFO("%s: %s", on ? "paused" : "no longer paused",
             why == RT_PAUSE_UPRIGHT ? "the tablet is held upright" : "the app is in the background");
}

void rt_service_irq(void)
{
    if (in_isr || !cpu.ifl)
        return;
    /* The guest thread waits here, where it takes interrupts anyway: the
     * timer thread resyncs after the gap and at most 8 ticks follow. */
    while (atomic_load(&paused))
        host_sleep_us(20000);
    rt_irq_pending = 0;
    input_service();
    unsigned n = atomic_exchange(&pit_pending, 0);
    /* After a long stall deliver a few ticks, not hundreds in a burst. */
    if (n > 8)
        n = 8;
    while (n--)
        deliver(0);
    video_frame_tick();
}

static uint16_t pit_count_now(void)
{
    uint32_t div = atomic_load(&pit_divisor);
    uint64_t ticks = (host_time_us() - pit_epoch_us) * PIT_HZ / 1000000u;
    return (uint16_t)(div - (ticks % div));
}

uint8_t pit_port_in(uint16_t port)
{
    if (port != 0x40)
        return 0xFF;
    uint16_t v = pit_latched ? pit_latch : pit_count_now();
    uint8_t out;
    if (pit_access == 1)
        out = v & 0xFF;
    else if (pit_access == 2)
        out = v >> 8;
    else {
        out = pit_read_flip ? (v >> 8) : (v & 0xFF);
        pit_read_flip ^= 1;
        if (!pit_read_flip)
            pit_latched = false;
        return out;
    }
    pit_latched = false;
    return out;
}

void pit_port_out(uint16_t port, uint8_t v)
{
    if (port == 0x43) {
        int ch = v >> 6;
        int acc = (v >> 4) & 3;
        if (ch != 0)
            return;
        if (acc == 0) {
            pit_latch = pit_count_now();
            pit_latched = true;
            pit_read_flip = 0;
            return;
        }
        pit_access = acc;
        pit_lohi_flip = 0;
        pit_read_flip = 0;
        return;
    }
    if (port != 0x40)
        return;
    bool done = false;
    if (pit_access == 1) {
        pit_new_div = v;
        done = true;
    } else if (pit_access == 2) {
        pit_new_div = (uint16_t)(v << 8);
        done = true;
    } else {
        if (!pit_lohi_flip) {
            pit_new_div = v;
            pit_lohi_flip = 1;
        } else {
            pit_new_div |= (uint16_t)(v << 8);
            pit_lohi_flip = 0;
            done = true;
        }
    }
    if (done) {
        uint32_t d = pit_new_div ? pit_new_div : 65536;
        atomic_store(&pit_divisor, d);
        INFO("PIT channel 0 set to %.1f Hz", (double)PIT_HZ / d);
    }
}

uint8_t pic_port_in(uint16_t port)
{
    if (port == 0x21)
        return pic_mask[0];
    if (port == 0xA1)
        return pic_mask[1];
    return 0;
}

void pic_port_out(uint16_t port, uint8_t v)
{
    if (port == 0x21)
        pic_mask[0] = v;
    else if (port == 0xA1)
        pic_mask[1] = v;
    /* 0x20/0xA0: EOI and OCW3, nothing to do without real priorities */
}
