/* Moving the map with the keyboard and the middle mouse button.
 *
 * The original scrolls 96 pixels per press of an arrow key: 0x443ffc calls
 * 0x4491ac (EAX map view, EDX and EBX the distance in map pixels) on the
 * game window's map view at +0xd9. Here the arrow keys and W, A, S, D move
 * the map smoothly while they are held, at the speed chosen on the
 * ReSettlered II page, and dragging with the middle button moves the map with
 * the pointer as if grabbing it. The right button does the same while the
 * setting drag_board is on (input_drag_board, the default with the
 * ReSettlered II improvements); then zoom.c keeps the game's own right-drag,
 * which moves the camera the way the pointer goes, from starting. With the
 * setting off, right-drag is the game's.
 *
 * While keyboard scrolling is on, S and the arrows no longer reach the
 * game's own handler (S does nothing visible there). W, A and D still do,
 * so the "winter" cheat can be typed. A key only counts as held while the
 * game window got its press and the host still reports it down, so a key
 * let go over another window does not keep scrolling. */
#include "features.h"
#include "host.h"

typedef struct {
    int game;       /* code in the game's key event */
    int host;       /* scancode the runtime saw, 0x100 for E0 keys */
    int dx, dy;
} Key;

static const Key keys[] = {
    {0x11, 0x11, 0, -1}, {0x1e, 0x1e, -1, 0}, {0x1f, 0x1f, 0, 1}, {0x20, 0x20, 1, 0},
    {0x66, 0x148, 0, -1}, {0x68, 0x14b, -1, 0}, {0x6b, 0x150, 0, 1}, {0x69, 0x14d, 1, 0},
};
#define NKEYS (int)(sizeof keys / sizeof keys[0])

/* screen pixels per second for "Langsam", "Normal", "Schnell" */
static const int speeds[] = {500, 900, 1600};

static bool down[NKEYS];
static uint32_t key_view;           /* the map view the keys scroll */
static uint64_t last_us;
static double rest_x, rest_y;       /* fractions of a map pixel not moved yet */

static bool drag;
static uint32_t drag_view;
static int drag_x, drag_y;
static double drag_rest_x, drag_rest_y;

bool camera_key(uint32_t game, int key)
{
    if (!settings_get("camera_keys", 1))
        return false;
    int code = key & 0x7f;
    for (int i = 0; i < NKEYS; i++) {
        if (keys[i].game != code)
            continue;
        down[i] = !(key & 0x80);
        key_view = RD(game + 0xd9);
        return code == 0x1f || code >= 0x66;
    }
    return false;
}

static void scroll(uint32_t window, int dx, int dy)
{
    EAX = window;
    EDX = (uint32_t)dx;
    EBX = (uint32_t)dy;
    MOD_CALL(FN_MAP_SCROLL);
    WW(window + 0x39, 1);   /* render again */
}

void camera_frame(uint32_t window, double per_map, bool inside)
{
    CPU saved = cpu;

    if (window == key_view) {
        uint64_t now = host_time_us();
        double dt = last_us ? (now - last_us) / 1e6 : 0;
        last_us = now;
        if (dt > 0.05)
            dt = 0.05;
        int dx = 0, dy = 0;
        bool on = settings_get("camera_keys", 1);
        for (int i = 0; i < NKEYS; i++) {
            if (down[i] && on && input_key_held(keys[i].host)) {
                dx += keys[i].dx;
                dy += keys[i].dy;
            } else {
                down[i] = false;
            }
        }
        if (dx || dy) {
            int k = settings_get("camera_speed", 2) - 1;
            double step = speeds[k < 0 ? 0 : k > 2 ? 2 : k] * dt * per_map;
            rest_x += dx * step;
            rest_y += dy * step;
            int mx = (int)rest_x, my = (int)rest_y;
            rest_x -= mx;
            rest_y -= my;
            if (mx || my)
                scroll(window, mx, my);
        }
        /* the fraction stays when the keys are let go: zoom.c shows it, so
         * dropping it would make the map jump back */
    }

    int px, py, buttons = input_mouse_buttons();
    bool grab = ((buttons & 4) && settings_get("middle_drag", 1)) || ((buttons & 2) && input_drag_board());
    if (!grab || !input_host_pointer(&px, &py)) {
        drag = false;
    } else if (!drag) {
        if (inside) {
            drag = true;
            drag_view = window;
            drag_x = px;
            drag_y = py;
        }
    } else if (window == drag_view && (px != drag_x || py != drag_y)) {
        /* the map follows the pointer */
        drag_rest_x += (drag_x - px) * per_map;
        drag_rest_y += (drag_y - py) * per_map;
        int mx = (int)drag_rest_x, my = (int)drag_rest_y;
        drag_rest_x -= mx;
        drag_rest_y -= my;
        drag_x = px;
        drag_y = py;
        if (mx || my)
            scroll(window, mx, my);
    }
    cpu = saved;
}

/* How far the camera is beyond the whole map pixels the game scrolled, in
 * map pixels (each below 1 in size); zoom.c shows the map that much
 * further on */
void camera_fraction(uint32_t window, double *fx, double *fy)
{
    double x = 0, y = 0;
    if (window == key_view) {
        x += rest_x;
        y += rest_y;
    }
    if (window == drag_view) {
        x += drag_rest_x;
        y += drag_rest_y;
    }
    /* keys and a drag at once can add up past a whole pixel */
    *fx = x > 0.999 ? 0.999 : x < -0.999 ? -0.999 : x;
    *fy = y > 0.999 ? 0.999 : y < -0.999 ? -0.999 : y;
}
