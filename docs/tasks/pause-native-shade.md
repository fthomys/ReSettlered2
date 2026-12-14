# Make the pause's darkening native

The pause costs frames at a large UI. Every frame the pause widget sends
each pixel of the game window twice through the darkening table, in
recompiled code. Measured on the Mac (60 Hz, window 2734x1770, `--fps`),
the same with Match UI and with a separate map scale:

| UI scale | Screen | Work per frame running | Paused | fps paused |
|---|---|---|---|---|
| 200% | 1360x884 | ~1.8 ms | ~8 ms | 60 |
| 100% | 2728x1770 | ~2.2 ms | ~28 ms | 21 |

A larger screen or a 120 Hz display ends lower (15 fps was seen).

## Where the time goes

| German | What |
|---|---|
| 0x489535 | EAX table object (bytes at +6), EDX bitmap: width +0x10, height +0x12, row length +0x18, pixels from the data object (+0x14, vtable +0x20). Calls 0x496677 |
| 0x496677 | EAX pixels, EDX table, EBX width, ECX height, one stack argument (row length minus width), `ret 4`: calls 0x560000 once per row. Its only caller is 0x489535 |
| 0x560000 | The row: cdecl (row, table, count), `p[i] = table[p[i]]`, unrolled by four. Its only caller is 0x496677. Leaves EAX the last byte written (0 for count 0), EBX the table, ECX 0, EDI the row's end |

The pause widget and the table are in
[game-notes.md](../game-notes.md#the-map-view) (the pause paragraph).

## Plan

1. Map 0x560000 (or 0x496677) to the English and GOG builds with
   `tools/addrmap.py` and add `FN_SHADE_ROW` to all three `addr.h`.
2. Replace it with a native loop in a patch, `MOD_REPLACE(FN_SHADE_ROW)`,
   keeping the registers listed above, then `MOD_RETURN(0)`. Replacing
   0x496677 instead saves the per-row calls too; then it is `MOD_RETURN(4)`.
3. Measure with `--fps --ui-scale 100` in a window: pause with P, compare
   the work per frame with the table above.
4. Check that the picture is unchanged: `tests/scripts/map-scale-live.txt`
   on all three builds, and a pause with Match UI. The darkened screens
   must match the ones before the change pixel for pixel.
5. Add the function to `docs/game-notes.md` and the patch to
   `docs/patches.md` if it shows there, then delete this page.
