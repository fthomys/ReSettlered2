/* Touch screens: fingers become the mouse the game knows.
 *
 *   tap                   left click
 *   hold still            right click (closes windows, cancels)
 *   tap two fingers       right click, between them
 *   drag one finger       right-drag, which scrolls the map (or grabs it,
 *                         input_drag_board) and moves sliders
 *   pinch two fingers     the wheel, which zooms the map (patches/s2/zoom.c)
 *
 * SDL makes a mouse of the first finger by itself, which only ever clicks
 * left; platform_sdl.c turns that off where touch.c is used and hands the
 * finger events here, already in the game's pixels. */
#include <math.h>

#include <SDL3/SDL.h>

#include "host.h"
#include "rt.h"

/* in game pixels and microseconds: a finger wanders a few pixels even when
 * it means to stand still */
#define SLOP 10.0f
#define HOLD_US 450000
/* how much the distance between two fingers changes for one wheel step */
#define PINCH_STEP 1.18f
/* A click's button stays down this long: parts of the game (the title
 * picture) look at the button now and then instead of at its events. */
#define CLICK_US 60000
/* two fingers that touch and leave within this time, without pinching,
 * are a tap */
#define TAP2_US 300000

static struct {
    SDL_FingerID id, second;
    int fingers;
    float x0, y0, x, y;
    uint64_t t0;
    enum { IDLE, PENDING, DRAGGING, DONE, PINCH } state;
    float sx, sy;               /* the second finger */
    float pinch_ref;
    uint64_t pinch_t0;
    bool pinch_moved;           /* zoomed, or already tapped */
    int held;                   /* button of a click not yet released */
    int hx, hy;
    uint64_t held_until;
} t;

static void click(int x, int y, int button)
{
    input_push_mouse(x, y, button);
    t.held = button;
    t.hx = x;
    t.hy = y;
    t.held_until = host_time_us() + CLICK_US;
}

static float finger_distance(void)
{
    return hypotf(t.x - t.sx, t.y - t.sy);
}

static void release_drag(void)
{
    if (t.state == DRAGGING)
        input_push_mouse((int)t.x, (int)t.y, 0);
}

void touch_event(const union SDL_Event *e)
{
    const SDL_TouchFingerEvent *f = &e->tfinger;
    switch (e->type) {
    case SDL_EVENT_FINGER_DOWN:
        t.fingers++;
        if (t.held) {
            input_push_mouse(t.hx, t.hy, 0);
            t.held = 0;
        }
        if (t.fingers == 1) {
            t.id = f->fingerID;
            t.x0 = t.x = f->x;
            t.y0 = t.y = f->y;
            t.t0 = host_time_us();
            t.state = PENDING;
            /* the pointer goes where the finger is, so buttons light up
             * and the click lands there */
            input_push_mouse((int)t.x, (int)t.y, 0);
        } else if (t.fingers == 2) {
            release_drag();
            t.second = f->fingerID;
            t.sx = f->x;
            t.sy = f->y;
            t.state = PINCH;
            t.pinch_ref = finger_distance();
            t.pinch_t0 = host_time_us();
            t.pinch_moved = false;
        }
        break;
    case SDL_EVENT_FINGER_MOTION:
        if (t.state == PINCH) {
            if (f->fingerID == t.id) {
                t.x = f->x;
                t.y = f->y;
            } else if (f->fingerID == t.second) {
                t.sx = f->x;
                t.sy = f->y;
            }
            float d = finger_distance();
            if (t.pinch_ref > 0 && d > 0) {
                while (d > t.pinch_ref * PINCH_STEP) {
                    input_push_wheel(1);
                    t.pinch_ref *= PINCH_STEP;
                    t.pinch_moved = true;
                }
                while (d < t.pinch_ref / PINCH_STEP) {
                    input_push_wheel(-1);
                    t.pinch_ref /= PINCH_STEP;
                    t.pinch_moved = true;
                }
            }
            break;
        }
        if (f->fingerID != t.id)
            break;
        t.x = f->x;
        t.y = f->y;
        if (t.state == PENDING && hypotf(t.x - t.x0, t.y - t.y0) > SLOP) {
            /* the drag starts where the finger first touched */
            input_push_mouse((int)t.x0, (int)t.y0, 2);
            t.state = DRAGGING;
        }
        if (t.state == DRAGGING)
            input_push_mouse((int)t.x, (int)t.y, 2);
        break;
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        if (t.fingers > 0)
            t.fingers--;
        if (t.state == PINCH) {
            if (!t.pinch_moved && e->type == SDL_EVENT_FINGER_UP &&
                host_time_us() - t.pinch_t0 < TAP2_US)
                click((int)((t.x + t.sx) / 2), (int)((t.y + t.sy) / 2), 2);
            t.pinch_moved = true;
            /* the finger left on the glass does nothing until it is lifted,
             * or until another one starts a new pinch with it; without
             * clearing pinch_ref its motion went on measuring against the
             * lifted finger and zoomed the map */
            t.pinch_ref = 0;
            if (f->fingerID == t.id) {
                t.id = t.second;
                t.x = t.sx;
                t.y = t.sy;
            }
            if (t.fingers == 0)
                t.state = IDLE;
            break;
        }
        if (f->fingerID != t.id)
            break;
        if (t.state == PENDING && e->type == SDL_EVENT_FINGER_UP) {
            click((int)t.x0, (int)t.y0, 1);
        }
        release_drag();
        t.state = IDLE;
        break;
    }
}

/* every frame: a finger that stays still long enough is a right click */
void touch_poll(void)
{
    uint64_t now = host_time_us();
    if (t.held && now >= t.held_until) {
        input_push_mouse(t.hx, t.hy, 0);
        t.held = 0;
    }
    if (t.state == PENDING && now - t.t0 >= HOLD_US) {
        click((int)t.x0, (int)t.y0, 2);
        t.state = DONE;
    }
}
