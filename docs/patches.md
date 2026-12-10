# Patches and settings

ReSettlered II's own pages: in the main menu, Options, the green
"ReSettlered II" button; in a game, Alt+O or the same button in the game
menu; and in the launcher. All three show the same list
(`runtime/patchlist.h`) and save into `settings.ini` in the data folder.

## Patches

Every change to the game that can be switched. What is not ticked plays as
in the original. A sub-patch stands indented under its patch and is grey
while that one is off; a value is a button that steps through its values.
Every patch acts at once, in a running game too. Game patches and fixes
ask first, since they change how the game plays and a game started
without them may run into errors.

| Group | Patch | Default | What it does |
|---|---|---|---|
| Comfort | Move the map with keys | on | the arrow keys and W, A, S, D scroll smoothly while held |
| | Key scrolling speed | normal | slow, normal, fast |
| | Middle button drags the map | on | drag the map with the middle button |
| | Right button grabs the map | on | the map follows the mouse while the pointer stays where the drag began; off, right-drag moves the camera the way the pointer goes, as in 1996 |
| | Wheel zoom | on | zoom 100% to 600% with the wheel |
| | Activity window: pointer stays put | on | the pointer stays where it is when the activity window opens and closes; off, the game moves it onto the window's first button and back |
| | Activity window: autofocus | on | after a click on another spot of the land, the activity window shows the name of the building under the pointer at once; off, only after a click into the window, as in 1996 |
| | Smooth scrolling | on | the map moves by fractions of a game pixel where a game pixel covers several screen pixels (phones, zoom) |
| | Figures walk smoothly | off | settlers, donkeys, ships and animals are drawn between their last two steps, so they move evenly, one step behind the simulation |
| | Frame rate of the display | on | the game draws at the display's refresh rate (or an even fraction of it when frames take too long); off, a steady 60 as in 1996 |
| | At most | as the display | or at most 60, 120, 144 or 240 frames a second |
| | Game speed up to 4x (V) | on | V steps through 1x, 2x and 4x, kept for the next start; off, V switches between 1x and 2x |
| | Speed at start | 1x | 1x, 2x, 4x |
| | Shuffle the music | off | the 14 MIDI songs take turns in random order, each one once before any comes again; off, a song repeats until you pick another in the music window, as in 1996 |
| | Plays per song | 2 | 1, 2 or 3 times before the next song |
| Game | Seafaring in free games | off | the shipyard builds ships on maps with harbour sites |
| | Generate harbour sites | on | a free game on a map without harbour sites gets some, where the campaign maps have theirs: castle sites by the coast, at least 10 nodes apart |
| Fixes | Fix the ship transport | off | faults of the game's ship transport ([game-notes.md](game-notes.md#ship-transport)), each a sub-patch |
| | No empty ship trips | on | a ship's load is rounded up, so the same empty trip is not chosen again and again |
| | No harbour wants left standing | on | a request deleted while counted at a harbour is taken off there, so ships stop bringing carriers nobody waits for |
| | No crash when a harbour falls | on | ships bound for a destroyed harbour's anchorage are reset instead of reading its freed record |
| Cheats | Roman campaign: all chapters open | off | the chapter chooser offers all ten chapters; the real progress (`SAVEMISSION.DAT`) is not touched |
| | World campaign: all lands open | off | every land of the world map may be played; `SAVEMISSION2.DAT` is not touched |

Always on, without a switch: the German texts call the geologist
"Geologe" instead of "Gelehrter" (scholar), in the job's name and on its
buttons; the campaign's letters keep their wording, since there the word
sometimes means scholars.

The launcher's first start offers two ticks for the whole groups: comfort
patches (on) and game patches (off). On a phone the page leaves out what
needs a keyboard or a mouse and gives the rest their touch names ("Finger
grabs the map", "Zoom with two fingers").

Seafaring works on maps that bring harbour sites (Korobo has 12) or with
generated ones. Afrika, Grönland and several maps of the Mission CD have no
coast that fits, so they get none. Ships and expeditions have not been
played through yet.

## Settings

What changes no game:

| Setting | What it does |
|---|---|
| Fullscreen | the same as Alt+Enter |
| Scaling | sharp pixels or smooth |
| Dynamic resolution | the game's size follows the window or the screen (on by default) |
| UI scale, Map scale | windows and menus at one size, the map at another ("Match UI" keeps them together) |
| Music | automatic, FM, General MIDI, Settlers DS or off; takes effect at the next start |
| Discord status | on by default |
| Show frame rate | three lines in the corner: the game's frames and their times, the presents against the display's rate, the upload time (`--fps` does the same) |

A phone shows only scaling, the resolution and scale settings, music and
"Show frame rate".

The game's resolution menu (Options, then the in-game resolution) also
lists the window or screen at 100% to 300%. Picking one of the game's own
640×480, 800×600 or 1024×768 turns dynamic resolution off.

## Music

| `--music` or setting | Music |
|---|---|
| `auto` | FM if the game's `MDI.INI` names an FM driver, General MIDI otherwise |
| `fm` | the game's FM drivers (SBPRO2, SBPRO1, SBLASTER, ADLIB, OPL3), recompiled, through Nuked OPL3 |
| `gm` | General MIDI through TinySoundFont; needs a SoundFont |
| `ds` | the two recorded pieces of Die Siedler DS, menu and game, with the game's music switch and volume |
| `off` | none |

The AdLib Gold driver is not recompiled (it needs the card's extra chip);
with it selected the music is General MIDI. The launcher's Settings,
SoundFont, downloads GeneralUser GS 2.0.3 by S. Christian Collins (31 MB)
from this project's release `soundfont-generaluser-gs-2.0.3`, with its
license, or takes any `.sf2`. The game looks for a SoundFont in
`--soundfont`, `S2R_SOUNDFONT`, the data folder's `soundfonts/`, the game
folder, `soundfonts/` next to the program and the system's places.

## Keys

| Key | What it does |
|---|---|
| V | game speed 1x, 2x, 4x |
| Arrow keys, W A S D | move the map |
| X | toggle building status |
| Middle button, drag | move the map |
| Right button, drag | grab the map or move the camera |
| Mouse wheel | zoom |
| Alt+Enter | fullscreen on and off |
| Alt+O | the ReSettlered II overlay in a game |
| PrintScreen | a screenshot into `Pictures/ReSettlered2/` |

S also toggles building status when "Move the map with keys" is off.

The game's language comes from the build, or from its command line
(`-- DT` or `-- ENG`) when `DATA/TXT/` has the texts for it. The English
(UK) copy has both; the German and GOG ones only their own. The pages of
ReSettlered II and the overlay have [their own language](launcher.md#languages).
