# NeoDial

Replacement firmware for the [Fosi DAP Neo](https://fosiaudio.com), built around its wheel. An orange pointer stays still and the content moves under it, one step per click. Turning only looks; pressing OK acts.

<table>
  <tr>
    <td align="center"><img src="docs/images/home.gif" width="180" alt="Home: turning the dial of sources"><br>Home</td>
    <td align="center"><img src="docs/images/shelf.gif" width="180" alt="Shelf: turning through a rack of CD cases and opening one"><br>Shelf</td>
    <td align="center"><img src="docs/images/now-playing.gif" width="180" alt="Now Playing: the dial of controls rising"><br>Now Playing</td>
    <td align="center"><img src="docs/images/radio.gif" width="180" alt="Radio: tuning between stations through static"><br>Radio</td>
  </tr>
</table>

Recorded in the simulator with an invented library. The screens are the same on the player.

NeoDial is unofficial: it isn't made, endorsed or supported by Fosi Audio. Fosi Audio and DAP Neo are trademarks of their owner. Installing it is at your own risk; read [Going back to the stock firmware](docs/going-back-to-stock.md) first.

## What it does

- **Home**: a dial of sources with a live readout of each: Library, Shelf, Playing, Radio, Books, Podcasts and Settings.
- **Shelf**: every album as a rack of CD cases. Turn through them; OK swings the case open to its songs.
- **Library**: songs, artists, album artists, albums, genres, playlists and folders, with fast A–Z jumps.
- **Now Playing**: the cover and a dial of controls that rises when you turn: play/pause, position, queue, shuffle/repeat and favourite.
- **Radio**: your own music as named stations (everything, playlists, favourites, genres, decades, forgotten, unplayed, late night) that play on a schedule. Tune between them through static. Add, hide and reorder stations on the player.
- **Books and Podcasts**, from `Audiobooks` and `Podcasts` folders, remembering where you stopped.
- **USB DAC**: a sound card for a computer or phone, with the wheel as its volume knob.
- **Bluetooth** headphones, an equalizer, a sleep timer, light and dark palettes, screen dimming and Auto off.
- FLAC, ALAC, MP3, AAC, Opus, Ogg Vorbis, QOA and WAV.

## Installing

1. **Back up your stock firmware first** ([how](docs/going-back-to-stock.md)). Each release also carries Fosi Audio's official stock firmware for emergencies, but your own backup is the exact firmware your player came with and works from any computer.
2. Download `DP3_Vnnn.IMG` from the latest release.
3. Connect the Neo over USB and copy the file to the top level of its internal storage (not the microSD card).
4. Eject, unplug, and switch the Neo off and on. The stock firmware installs it and NeoDial starts.

To update, copy the new file the same way while NeoDial runs, then eject and unplug: NeoDial installs it and switches off. Everything else, including the controls, is in the [user guide](docs/user-guide.md).

## Built on EchoPod

NeoDial is an interface on top of the [EchoPod](https://github.com/BasilSkyWalk/echopod) engine (the open firmware for the FiiO Echo Mini), which does the playback, decoding, library, Bluetooth and the Neo's hardware. The engine lives in `engine/` as a git subtree of this repository's `engine-line` branch. General engine fixes go into EchoPod first; NeoDial-only hooks stay on `engine-line`. See `docs/CONTRIBUTING.md`.

- `docs/SPEC.md`: the product spec (written under the working names Dial and FosiOS). It decides behaviour.
- `docs/now-playing.md`: the Now Playing dial and the side buttons.
- `docs/prototype.html`: the interactive prototype. It decides look and feel; open it in a browser.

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

This writes `build/neo/DP3_Vnnn.IMG` and `neo_slot.bin` (the same firmware as a slot image for recovery mode). The version (`ECHO_FIRMWARE_VERSION`, shown in Settings → About) and the image number (`ECHO_NEO_IMAGE_NUMBER`) are set in `CMakeLists.txt`: 1.0.0 is `DP3_V300.IMG`, and each release goes one number higher. Image numbers must stay above the stock firmware's 137. `build/neo/sd-card/.echo/neo_image.bin` is only needed if the Neo can't read its internal flash. See `engine/docs/neo-hardware.md`.

Code rules, the engine-first rule and commit style are in `docs/CONTRIBUTING.md`.

## Layout

```
engine/        the EchoPod engine (subtree of engine-line)
src/neodial/   the interface: implements the engine's app/app.h
tests/         host tests
docs/          user guide, recovery, spec and prototype
```

## Licence

GPL-3.0-or-later, like the engine. The Inter font is under the SIL Open Font License 1.1 (`engine/assets/fonts/inter/OFL.txt`).
