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

- **Home** is a dial of sources, each with a live readout: Library, Shelf, Playing, Radio, Books, Podcasts and Settings.
- **Shelf** shows every album as a rack of CD cases. OK swings a case open to its songs.
- **Library** lists songs, artists, album artists, albums, genres, playlists and folders, with fast A–Z jumps.
- **Now Playing** shows the cover. Turn the wheel and a dial of controls rises: play/pause, position, queue, shuffle/repeat and favourite.
- **Radio** turns your own music into stations that play on a schedule. You tune between them through static.
- **Books and Podcasts** come from `Audiobooks` and `Podcasts` folders and remember where you stopped.
- **USB DAC** makes the Neo a sound card for a computer or phone, with the wheel as its volume knob.
- It also has Bluetooth headphones, an equalizer, a sleep timer, light and dark palettes and a clock you set on the player.
- It plays FLAC, ALAC, MP3, AAC, Opus, Ogg Vorbis, QOA and WAV.

## Installing

1. **Back up your stock firmware first** ([how](docs/going-back-to-stock.md)).
2. Download `DP3_Vnnn.IMG` from the [latest release](https://github.com/BasilSkyWalk/NeoDial/releases/latest).
3. Connect the Neo over USB and copy the file to the top level of its internal storage (not the microSD card).
4. Eject, unplug, and switch the Neo off and on. The stock firmware installs it and NeoDial starts.

To update, copy the new file the same way while NeoDial runs, then eject and unplug. NeoDial installs it and switches off.

Each release also carries Fosi Audio's official stock firmware, passed on with their permission. It's for emergencies only: recovering a player that won't start, or going back to stock when something went wrong.

The [user guide](docs/user-guide.md) covers the controls and everything else.

## Built on EchoPod

NeoDial is an interface on top of the [EchoPod](https://github.com/BasilSkyWalk/echopod) engine, the open firmware for the FiiO Echo Mini. The engine does the playback, decoding, library, Bluetooth and the Neo's hardware. It lives in `engine/`.

## Building

Simulator and tests:

```
cmake --preset neo-sim
cmake --build --preset neo-sim
ctest --preset neo-sim
build/neo-sim/engine/platform/sim/echo_sim
```

In the simulator, the mouse wheel or arrow keys turn the wheel, Enter is OK, +/− is volume and P is power.

Neo firmware (needs `arm-none-eabi-gcc`):

```
cmake --preset neo
cmake --build --preset neo
```

This writes `build/neo/DP3_Vnnn.IMG` and `neo_slot.bin`, the same firmware as a slot image for recovery mode.

[CONTRIBUTING.md](docs/CONTRIBUTING.md) has the code rules, how engine changes land and how versions are numbered. [SPEC.md](docs/SPEC.md) is the product spec.

## Licence

GPL-3.0-or-later, like the engine. The Inter font is under the SIL Open Font License 1.1 (`engine/assets/fonts/inter/OFL.txt`).
