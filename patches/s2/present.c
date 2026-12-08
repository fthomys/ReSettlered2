/* Where a frame of the game ends.
 *
 * The game draws into its own buffers and copies only the changed
 * rectangles to the screen, through the banked VESA window. The runtime's
 * fallback takes every switch back to bank 0 as the end of a frame. At
 * 2560 pixels a bank holds 25 rows, so with the pointer near the top edge
 * a single frame went back to bank 0 several times: each time a half-drawn
 * picture was shown and the game held for up to 16 ms, which made the
 * pointer jump and everything stutter.
 *
 * 0x486b80 runs one pass of a window loop: it copies the dirty rectangles
 * to the screen and hands the event queue on. Both the game window and the
 * menus run through it, about 60 times a second, so its return is the end
 * of a frame. */
#include "features.h"

MOD("present", NULL);

MOD_REPLACE(FN_WINDOW_RUN)
{
    uint32_t win = EAX, sp = ESP, bp = EBP;
    MOD_ORIGINAL(FN_WINDOW_RUN);
    /* the wait for the next frame services interrupts */
    uint8_t alive = AL;
    CPU saved = cpu;
    video_frame_end();
    options_poll_changes();
    shuffle_frame();
    bool is_game = win && RD(win) == GAME_WINDOW_VTABLE;
    bool rebuild = alive && is_game && resolution_live_resize(win, sp, bp);
    if (is_game && (!alive || rebuild))
        zoom_restore_view(win);
    cpu = saved;
    if (rebuild)
        AL = 0;
}
