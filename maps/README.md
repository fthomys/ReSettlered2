# Maps that come with ReSettlered II

Settlers II maps (`.SWD`, the format of the game's own maps in `WORLDS\`)
that ReSettlered II brings along. `make` copies them next to the program
(`build/maps/`), and the free game's map chooser lists them under its own
button, "ReSettlered" (`patches/s2/maps.c`; the chooser's buttons are too
narrow for the full name).

| File | Map | Size | Players | Harbour sites |
|---|---|---|---|---|
| `KOROBO.SWD` | Korobo | 196×220 | 7 | 12 |

Korobo was made by the maintainer for ReSettlered II and is part of the
project under its license. It brings its own harbour sites, so ships and
harbours work on it without the "Seafaring in free games" switch.

A map added here must be free to share: made for the project, or under a
license that allows it. Maps from the game itself never go here, and
neither do the maps of Die Siedler DS: `--ds-maps` takes those from
the player's own cartridge image into the data folder. Names
follow DOS rules (8.3, the game lists them that way).
