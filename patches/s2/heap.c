/* Large requests to the game's heap in the log.
 *
 * The game takes its screen buffers, maps and pictures from one heap of
 * HEAP_MAX_SIZE bytes (the runtime passes enough for 6144x3840) and ends
 * with "HEAP: Out of memory" when a request does not fit, writing the
 * heap's blocks into HEAP.LOG. That file says how full the heap was, not
 * who filled it; with the log at "detailed" (-v) this adds every request
 * of a quarter megabyte or more and the code it came from. */
#include "features.h"

#define LARGE (256 * 1024)

MOD("heap", NULL);

MOD_REPLACE(FN_HEAP_ALLOC)
{
    uint32_t bytes = EDX, caller = RD(ESP);
    if (bytes >= LARGE)
        DEBUG("heap: %u bytes for %#x", bytes, caller);
    MOD_ORIGINAL(FN_HEAP_ALLOC);
}
