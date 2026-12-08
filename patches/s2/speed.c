/* Game speed.
 *
 * The game already has a speed factor: the word at 0x5f7928 says how many
 * times the main loop runs the simulation step 0x4271fb per frame, and the
 * map view shows a marker while it is above 1. In the original, V toggles
 * it between 1 and 2, and with the "winter" cheat Alt+1 to Alt+6 set 1, 2,
 * 5, 10, 25 or 100. With the patch on (P_SPEED), V steps through 1, 2 and
 * 4, and the speed is kept in settings.ini for the next start; off, V does
 * what it did in 1996. */
#include "features.h"
#include "patchlist.h"

#define KEY_V       0x2f

static const int steps[] = {1, 2, 4};
#define NSTEPS (int)(sizeof steps / sizeof steps[0])

static void speed_apply(int factor)
{
    WW(SPEED, (uint16_t)factor);
}

int speed_get(void)
{
    return RW(SPEED);
}

void speed_after_key(int key, int before)
{
    if (key != KEY_V || speed_get() == before || !patch_on(P_SPEED))
        return;
    int next = steps[0];
    for (int i = 0; i + 1 < NSTEPS; i++)
        if (steps[i] == before)
            next = steps[i + 1];
    speed_apply(next);
    settings_set(patch_defs[P_SPEED_START].key, next);
}

/* The patch or its starting speed changed on the Patches page, or the
 * game starts */
void speed_patch_changed(void)
{
    int f = patch_on(P_SPEED) ? patch_get(P_SPEED_START) : 1;
    for (int i = 0; i < NSTEPS; i++)
        if (steps[i] == f)
            speed_apply(f);
}

MOD("speed", speed_patch_changed);
