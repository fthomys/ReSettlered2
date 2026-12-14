# Check the pause addresses of the English and GOG builds

`PAUSED` and `SHADE_TABLE` in `patches/s2/v151_en/addr.h` and
`patches/s2/v151_gog/addr.h` were derived, not mapped: the data around
them sits at a fixed distance from the German build (English -0x1a, GOG
-0xd6, the same for `GRAPHICS` below and `PICTURE_SET_Y` above). Only the
German `S2.EXE` was at hand, so `tools/addrmap.py` and a test run are
still missing.

| Name | German | English | GOG |
|---|---|---|---|
| `SHADE_TABLE` | 0x60124c | 0x601232 | 0x601176 |
| `PAUSED` | 0x601282 | 0x601268 | 0x6011ac |

On Windows, for each build:

1. Map the German addresses with `tools/addrmap.py` and compare.
2. Run `tests/scripts/map-scale-live.txt` as `docs/development.md` lists
   it (`S2R_DESKTOP=2720x1768 --ui-scale 200`, a scratch `--user-dir`):

   ```
   S2R_DESKTOP=2720x1768 build/en/resettlered.exe -g orig-theotherversion/Settlr2G/SETTLER2 \
       --headless --nosound --ui-scale 200 --user-dir $SCRATCH/user-en --shots $SCRATCH/en \
       --script tests/scripts/map-scale-live.txt
   S2R_DESKTOP=2720x1768 build/gog/resettlered.exe -g orig-gog/extracted \
       --headless --nosound --ui-scale 200 --user-dir $SCRATCH/user-gog --shots $SCRATCH/gog \
       --script tests/scripts/map-scale-live.txt
   ```

3. Look at the shots: `paused-75.png` shows the map darkened, not black or
   dark red, and `resumed.png` shows it bright again. Every shot keeps the
   black edges of the buttons.

A wrong address only touches the pause with a separate map scale. Delete
this page in the commit that confirms or corrects the addresses.
