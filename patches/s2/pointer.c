/* The activity window leaves the pointer where it is (P_POINTER_STAYS,
 * GitHub issue #18).
 *
 * A left click on the land opens the activity window ("Aktionsfenster").
 * The game notes where the pointer is, puts the pointer on the window's
 * first button and, when the window closes, back on the noted spot. When
 * the spot changes while the window is open (0x444ca8 refreshes it with
 * 0x45b76f), the pointer goes onto the button again. Under DOS the mouse
 * driver reports only movement, so the game's pointer stayed where it was
 * put. Here the game's pointer follows the host pointer, which the game
 * does not move: the drawn pointer jumps onto the button, and at the next
 * movement of the mouse back to where the player's hand left it.
 *
 * All three moves go through FN_POINTER_TO, and nothing else calls it, so
 * while the patch is on it does nothing. */
#include "features.h"
#include "patchlist.h"

MOD_REPLACE(FN_POINTER_TO)
{
    if (patch_on(P_POINTER_STAYS))
        MOD_RETURN(0);
    MOD_ORIGINAL(FN_POINTER_TO);
}

MOD("pointer", NULL);
