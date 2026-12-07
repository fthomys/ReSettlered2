/* Productivity window: a write through pointers the GOG build never sets.
 *
 * The statistics window "Produktivität" ("Productivity") has a row for
 * each of 20 production buildings and keeps each row's bar in an array at
 * +0x6b. In the Roman campaign a building the chapter does not allow yet
 * gets a text instead of a bar, and its entry keeps whatever the heap left
 * there. Whenever a productivity changes, the window's refresh (vtable
 * +0x64) stores the new value into every bar, the missing ones too: one
 * byte at the stale pointer + 0x12. Under DOS/4GW nearly every address can
 * be written, so the byte went unnoticed unless the pointer ran past the
 * end of memory. ReSettlered II maps only the memory the game uses, and
 * the write faults: a player's GOG game crashed with a guest memory fault
 * at 0x5f294412 a few minutes in.
 *
 * The Gold builds (German and English, 1997) clear the entry and the
 * refresh skips it. The GOG executable is the earlier build of 1996 that
 * has neither. Here every entry the window leaves empty points at a spare
 * bar that nobody draws, so the refresh writes there. Nothing else reads
 * the array, and the window frees its widgets through its own child list,
 * which the spare bar is not on. On the Gold builds this changes nothing
 * but where the refresh's skipped write would have gone. */
#include "features.h"

#define ROWS        20
#define ROW_BARS    0x6b    /* the window's array of bar pointers */
#define BAR_SIZE    0x14    /* what the game allocates for one bar */

static uint32_t spare_bar;

MOD_REPLACE(FN_PROD_WINDOW)
{
    uint32_t window = EAX;
    for (int i = 0; i < ROWS; i++)
        WD(window + ROW_BARS + 4 * i, 0);
    MOD_ORIGINAL(FN_PROD_WINDOW);
    if (!spare_bar)
        spare_bar = mod_alloc(BAR_SIZE);
    int empty = 0;
    for (int i = 0; i < ROWS; i++) {
        if (RD(window + ROW_BARS + 4 * i) == 0) {
            WD(window + ROW_BARS + 4 * i, spare_bar);
            empty++;
        }
    }
    if (empty)
        DEBUG("prodfix: %d rows of the productivity window have no bar", empty);
}

MOD("prodfix", NULL);
