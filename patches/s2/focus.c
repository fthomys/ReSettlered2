/* The activity window becomes the active window again after a click on
 * another spot of the land (P_ACTIVITY_FOCUS, GitHub issue #21).
 *
 * The game sends mouse movements only to its active window, and only that
 * window lights up the button under the pointer and names it in its
 * bottom line. A click on the land makes the game window itself the
 * active one. If the click opens the activity window, opening it
 * (0x486718) makes the new window active. If the window is already open,
 * the game moves it to the new spot and gives it that spot's buttons
 * (FN_ACTIVITY_REFRESH), but the game window stays active, and the
 * activity window names nothing until the player clicks into it.
 *
 * The patch makes it active as opening does, which also puts it on top.
 * Keys still reach the game: they do while a newly opened activity window
 * is active too. Only that click on the land calls the refresh. */
#include "features.h"
#include "patchlist.h"

MOD_REPLACE(FN_ACTIVITY_REFRESH)
{
    uint32_t window = EAX;
    MOD_ORIGINAL(FN_ACTIVITY_REFRESH);
    if (!patch_on(P_ACTIVITY_FOCUS))
        return;
    CPU saved = cpu;
    EAX = RD(GAME_WINDOW);
    EDX = window;
    MOD_CALL(FN_WINDOW_ACTIVATE);
    cpu = saved;
}

MOD("focus", NULL);
