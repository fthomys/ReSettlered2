# Credits

*Die Siedler II* was made by Blue Byte. ReSettlered II contains none of it:
every player brings their own copy.

## Code in this repository

| Directory | What | License |
|---|---|---|
| `third_party/SDL3/include` | SDL3 3.4.22 headers | zlib |
| `third_party/tsf` | TinySoundFont, the General MIDI synthesizer | MIT |
| `third_party/nuked-opl3` | Nuked OPL3 1.8, the FM chip the recompiled music drivers program | LGPL 2.1 or later |
| `third_party/capstone` | Capstone 5.0.9, the x86 part: the recompiler's disassembler | BSD 3-clause; the X86 tables from LLVM under `LICENSE_LLVM.TXT` |
| `third_party/tinycc` | TinyCC (libtcc), compiles the game code in the launcher | LGPL 2.1 or later; parts MIT (`RELICENSING`) |
| `third_party/stb` | stb_truetype 1.28, renders the launcher's fonts (commit 6b5799b) | public domain (or MIT) |
| `third_party/unifrakturcook` | UnifrakturCook, the typeface of the logo and the launcher's titles | SIL Open Font License 1.1 |
| `third_party/alegreyasans` | Alegreya Sans, the launcher's text (Google Fonts, commit 3fc01a2) | SIL Open Font License 1.1 |
| `third_party/cinzel` | Cinzel Black, the II of the logo and the launcher's title (Google Fonts, commit 45071f0) | SIL Open Font License 1.1 |

## In the packages

- SDL3, built from its source release (zlib).
- On Windows and Linux, the gcc that builds the game module, with
  binutils and what they load: from MSYS2 UCRT64 on Windows, from Ubuntu
  on Linux. Their licence notices and source downloads are in the
  package's `licenses/gcc/` (`tools/gcc-licenses.sh`).
- On Android, clang and lld from Termux, with their licence notices in
  the APK's `assets/licenses/clang/` (`tools/android-clang.py`).

## Downloaded on request

- [GeneralUser GS](https://www.schristiancollins.com/generaluser.php)
  2.0.3 by S. Christian Collins, the SoundFont the launcher offers. Its
  license allows the use in software and asks for a copy instead of links
  to the author's downloads, so the file and its license are assets of
  this project's release `soundfont-generaluser-gs-2.0.3`.

## Our own

- The logo and icons in `assets/`, drawn by `tools/logo.py`. They borrow
  the style of the game's title lettering, not the lettering itself.
- Korobo in `maps/`, made by the maintainer for ReSettlered II.

## Ideas

- Other recompilation projects ([Zelda 64: Recompiled](https://github.com/Zelda64Recomp/Zelda64Recomp),
  [Unleashed Recompiled](https://github.com/hedge-dev/UnleashedRecomp))
  showed how to ship a program and take only the game from the player; the
  launcher's first start follows Unleashed Recompiled's.
- [Return to the Roots](https://www.rttr.info/) set the bar for a smooth
  picture. It is GPL software; ReSettlered II took ideas from it, no code.
