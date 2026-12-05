# NeoDial

Replacement firmware for the Fosi DAP Neo, designed around the Neo's turning wheel. A fixed orange pointer stays put and the content moves one step per click under it; turning only looks, pressing OK acts.

NeoDial is an interface on top of the [EchoPod](https://github.com/BasilSkyWalk/echopod) engine, which lives in `engine/` as a private copy (a git subtree of this repository's `engine-line` branch). General engine fixes go into echopod first; NeoDial-only hooks stay on `engine-line`. See `docs/CONTRIBUTING.md`.

- `docs/SPEC.md`: the product spec (written under the working names Dial and FosiOS). It decides behaviour.
- `docs/prototype.html`: the interactive prototype. It decides look and feel; open it in a browser.

## Status

- M1: the input model, the Paper palette, status bar, toasts, the volume overlay, slides, and Home's selector dial with readouts for Playing, Shelf, Playlists and Settings.
- M2: the Shelf (album spines under a fixed pointer, the A–Z scale on fast spins), album and playlist track lists (song title first, tag order), Playlists, and Now Playing (round cover, a flat placeholder ring until M4, preview of the next and previous songs, seeking that speeds up).
- Next: M3, Radio.

Fonts: `tools/build_fonts.py` renders NeoDial's Inter sizes from `assets/fonts.json` into `src/neodial/fonts.c`; run it after changing `assets/fonts.json` and commit the result (`--check` compares, on the same machine).

## Building

Clone with the engine:

```
git clone https://github.com/BasilSkyWalk/NeoDial.git
```

Simulator (240 × 320; the mouse wheel or arrow keys turn the wheel, Enter is OK, +/− volume, P power) and tests:

```
cmake --preset neo-sim
cmake --build --preset neo-sim
ctest --preset neo-sim
build/neo-sim/engine/platform/sim/echo_sim
```

Neo firmware (needs `arm-none-eabi-gcc`):

```
cmake --preset neo
cmake --build --preset neo
```

This writes `build/neo/DP3_V200.IMG`, `neo_slot.bin` for writing over Rockusb, and `build/neo/sd-card/.echo/neo_image.bin`, which must be copied to `/.echo/` on the SD card: the Neo reads its start-up code, fonts and decoders from it. See `engine/docs/neo-hardware.md`.

Code rules, the engine-first rule and commit style are in `docs/CONTRIBUTING.md`.

## Layout

```
engine/        echopod, private copy (subtree of engine-line)
src/neodial/    the interface: implements the engine's app/app.h
tests/         host tests
docs/          spec and prototype
```

## Licence

GPL-3.0-or-later, like the engine.
