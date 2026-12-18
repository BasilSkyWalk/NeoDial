# NeoDial: firmware spec for the Fosi DAP Neo

Name: **NeoDial** (until 2026-12-05 the working names were Dial and FosiOS). A replacement firmware for the Fosi Audio DAP Neo, built on the EchoPod engine, with an interface designed around the Neo's turning wheel.

Hand this file and `dial-prototype.html` to the implementing session together. Put them in the NeoDial repo as `docs/SPEC.md` and `docs/prototype.html`.

NeoDial lives in **its own repo** and uses **echopod as its engine**. Since 2026-12-03 the engine is a private copy in `engine/` (a git subtree of the `engine-line` branch), so NeoDial's hooks stay out of the public echopod repo until launch; general fixes still go into echopod first (`docs/CONTRIBUTING.md`). Section 3 says what goes where; read "submodule" there as this private copy.

---

## 0. How to use this document

- **This spec decides behaviour.** Where the spec and the prototype disagree on behaviour, the spec wins.
- **Now Playing and the side buttons** are specified in `docs/now-playing.md`, with their own prototype `docs/prototype-now-playing.html`. That file wins over this one and over both prototypes for those parts.
- **The prototype decides look and feel.** Layout, sizes, colours, timings and motion come from `dial-prototype.html`. Open it in a browser, and read its drawing code (`drawHome`, `drawTuner`, `drawNP`, `drawShelf`, `drawAlbum`, `drawLists`, `drawSettings`, `drawList`) for exact coordinates. The screen in the prototype is drawn at the real 240 × 320 size.
- **Things marked _Measure_** are unknowns that only the real hardware can answer. Don't guess them; leave them as named constants and report the measured values.
- **Things marked _Decide_** are open product decisions. Implement the default given, behind a constant or setting, and list them in the pull request.
- The sample library in the prototype (albums, artists, songs, the book and the podcast) is invented. Nothing from it ships.

---

## 1. Summary

The Neo's wheel physically turns, with clicks when scrolling that you can feel. NeoDial treats it as a dial rather than as an iPod click wheel. Every screen follows one rule: **a fixed orange pointer stays put, and the content moves one step per click under it.** Turning only ever looks; pressing OK is what acts.

What makes it different from other firmware:

1. **Home is an input selector**, like the knob on a hi-fi amplifier. A curved scale at the bottom picks a source; the top half shows a live readout for it.
2. **Radio**: stations made from your own library (rules, your playlists, stations you add) that play on a schedule set by the clock, so tuning in joins a song already in progress. Between stations you hear and see static.
3. **Paper and ink**: a warm light screen with one signal-orange accent, or its dark counterpart for the black Neo, instead of the usual black DAP interface.

---

## 2. Goals and non-goals

**Goals**

- Everything reviewers say the stock firmware gets wrong is fixed (section 10).
- The interface is driven by the wheel without counting presses, and accidental turns never act.
- It runs within the Neo's memory and drawing limits with smooth one-click motion.
- It can be developed in the desktop simulator first, and every screen in the prototype exists in the simulator before it goes to the device.

**Non-goals for the first release**

- Lossless or high-resolution Bluetooth codecs. The module is SBC only and send-only.
- Using the Neo as a USB DAC, unless EchoPod's existing USB DAC mode already works on the Neo unchanged.
- Making playlists on the player. Playlists come from `.m3u`/`.m3u8` files on the card.
- The text file for station rules (section 8.7). Phase 2.
- Full screens for Books and Podcasts. Home shows their readouts; opening them shows a toast until they're built.
- Theme files and a theme editor. EchoPod's theme system describes EchoPod's screens and stays with EchoPod. NeoDial's look is a fixed design with two palettes (section 6.1).

---

## 3. Repositories and structure

### 3.1 Two repos, one engine

| Repo | Owns | Doesn't own |
|---|---|---|
| `BasilSkyWalk/echopod` | The engine and the hardware: library and rescan, codecs, gapless playback on core 1, play queue and Up Next, resume, equalizer, Bluetooth, listening history, clock store, strip renderer, screen stack, key gestures, simulators, image packaging and flashing tools, **and Neo board support**. Also EchoPod the product (its screens, themes, theme editor). | Anything NeoDial-specific. |
| `BasilSkyWalk/NeoDial` | NeoDial the product: its screens, input model, Radio, palettes and drawing, its settings and save files, docs, issues, releases, website. | A copy of the engine. echopod is a git submodule at `engine/`, pinned to a commit. |

Reference only, not dependencies:

- `danielNZ27/NeoPod-Fosi-DAP-Neo-Custom-Firmware`: a Neo port of EchoPod. It split from EchoPod at v0.3.0 (28 October 2026), has 22 commits of its own, the last on 1 November 2026, and has never pulled from EchoPod since. Its board code is the reference for Neo support: the Neo panel init (`PANEL_VARIANT_NEO`), the OK key on GPIO2.14, the wheel on GPIO2.12/2.13 producing `KEY_WHEEL_UP`/`KEY_WHEEL_DOWN`, the CS43198 DAC, the headphone-detect fix on GPIO0.13, Bluetooth, and its flasher with manifest checks. Same licence, derived from EchoPod. **Move the source changes across by hand; don't merge its branch.** Leave its committed firmware images and `assets/DP3_V137.img` (which looks like Fosi's stock firmware) behind.
- `cfong2001/Fosi_DAP_Neo_CE`: reverse-engineering notes on the stock firmware and hardware (`analysis/`, `research/`), including how the stock installer finds an update file.

### 3.2 Rules between the repos

1. **NeoDial never patches the engine in its own tree.** If NeoDial needs something from the engine, it's added to echopod as a general hook (3.3), merged there, and NeoDial moves its pinned commit forward.
2. **Hooks are general, not NeoDial-shaped.** Name and design them so any interface could use them ("mix an extra source into the output", not "play radio static").
3. **echopod must keep building and passing its tests for the Echo Mini** after every hook. The Echo Mini build never links anything NeoDial needs that EchoPod doesn't.
4. **NeoDial's CI** builds and tests against the pinned commit on every push, and a scheduled job builds against echopod's latest `main` and opens a pull request to move the pin forward when it passes.
5. Both repos are GPL-3.0-or-later. Credit NeoPod in echopod's `CREDITS.md` for the Neo board work, and contact its author before the merge.

### 3.3 What echopod needs (engine hooks)

Each hook lands in echopod, with tests, before the NeoDial milestone that needs it.

| # | Hook | What it is | Needed by |
|---|---|---|---|
| E1 | **Neo board support** | `ECHO_BOARD` with `echo-mini` (default), `neo` and `neo-sim`. Neo board code from NeoPod, `KEY_WHEEL_UP`/`KEY_WHEEL_DOWN` in `core/key.h`, `WHEEL_STEPS_PER_CLICK` and wheel direction as board constants, portrait 240 × 320 in the simulator with the mouse wheel as the wheel. EchoPod's own interface runs on the Neo. | M0 |
| E2 | **Neo image packaging and flashing** | Build a `DP3_Vnnn.IMG` image in the format the stock installer accepts, with the card companions (`neo_*.bin` decoders, scanner) and a checksum manifest. Bring the flasher into echopod's `tools/` with its checks intact. | M0 |
| E3 | **Engine-only build** | A CMake option that builds the engine modules without EchoPod's app and screens, and exposes the module targets so another project can add its own interface and link the platform. | M1 |
| E4 | **Split `src/app`** | Platforms call 22 functions in `app/app.h` (`app_start`, `app_step`, `app_wake`, `app_release_audio`, `app_history_to_export`, the choice and DAC key calls, rescans). Move the non-interface parts of `src/app` (the player controller, the settings, library, favorites, equalizer and Bluetooth stores, listening history, scrobbler log, clock store, rescan, cover cache, card files) into a shared module, so an interface only supplies screens and implements `app/app.h`. EchoPod's screens stay in `src/app`. | M1 |
| E5 | **Wheel gestures** | `core/key_tracker` reports wheel steps with timestamps (for speed detection), and tap vs hold on OK and the volume keys with per-screen hold times. | M1 |
| E6 | **Library queries** | Read access NeoDial needs that isn't public yet: per-track duration, artist, genre, year and album; album favorites; the album's main cover colour, computed during the rescan and stored in the library; and a library generation number that changes on every rebuild. | M2 |
| E7 | **Listening history queries** | For a track or album: play count, last played time, and plays by hour of day. | M3 |
| E8 | **Queue provider** | Let the interface supply "what plays next" as a callback (a station's schedule), as well as a fixed list, while keeping gapless look-ahead. Start a track at an offset. | M3 |
| E9 | **Output mixer source** | Mix an extra source (noise, a tick) into the output on core 0 at a gain that can change smoothly, on wired and Bluetooth output, and play it alone when no track is playing. | M3 |
| E10 | **Audio tap** | A callback with each block of output samples and the track position it belongs to, for loudness capture, called only while playing at normal speed. Not needed since the loudness ring was dropped (section 9). | M4 |
| E11 | **Song favourites** | Not needed as an engine change: NeoDial keeps a song favourites store keyed by the existing `listen_stats_track_key` (artist, album and title), saved as `/.echo/song_favorites.bin` (`docs/now-playing.md` section 10). | M2 |

If a hook turns out to need a different shape, change it in echopod; don't work around it in NeoDial.

### 3.4 NeoDial's repo layout

```
dial/
  engine/            echopod, as a git submodule (pinned)
  src/
    radio/           station rules, membership index, permutation, schedule. Depends on engine core and library only. Fully unit-tested.
    dial/            screens, input model, palettes, drawing; implements app/app.h.
  platform/          thin wrappers that build the engine's sim and device platforms with NeoDial's interface
  tests/
  tools/             release packaging on top of echopod's Neo tools
  docs/              SPEC.md, now-playing.md, prototype.html, prototype-now-playing.html, neo-hardware.md
```

Keep to the engine's rules inside NeoDial too: no heap, static screen instances, module boundaries enforced by CMake, and the device RAM budget (section 12).

### 3.5 Save files on the card

- Engine files stay in `/.echo/`: the library, covers, settings the engine owns (volume, equalizer, Bluetooth devices, clock), listening history, resume.
- NeoDial's own files go in `/.neodial/`, so EchoPod and NeoDial can share a card without touching each other's files.

---

## 4. Hardware

**Known**

- Rockchip RKnano (RKnanoD family), two Cortex-M3 cores. Core 0 runs the app @0x0305xxxx; core 1 DSP @0x0100xxxx decodes, SRAM at 0x03000000, SD host at 0x60020000.
- 2-inch 240 × 320 RGB565 panel, 456 bitmaps, used upright, with its own image memory: there is **no framebuffer**. EchoPod draws in strips (`gfx/strip_renderer`) and can redraw only what changed (`gfx/frame_diff`).
- DSP overlays: MP3 (libMad), WMA, AAC, WAV, FLAC (+ hardware engine @0x01060000), Ogg Vorbis, ALAC, APE, DSD (DFF/DSF)
- A mechanical wheel read as a quadrature encoder on GPIO2.12/2.13, plus a centre OK button on GPIO2.14. The wheel turns; it has no up/down/left/right clicks.
- Side buttons: power (the orange one on the silver model), vol +, vol −, read through the ADC ladder.
- One CS43198 DAC, a 3.5 mm output only.
- Bluetooth module: SBC, send only.
- microSD card.

**_Measure_ before building the interface on the device (milestone M0)**

| Unknown | Why it matters | How |
|---|---|---|
| Clicks per full turn of the wheel, and quadrature transitions per click | One click must equal one step. NeoPod emits a key for every quadrature transition, which may be 2 or 4 per click. Add `WHEEL_STEPS_PER_CLICK`. | Count transitions over 10 full turns in the diagnostics screen. |
| Which direction is clockwise | Clockwise must mean "next / right / down". | Turn clockwise and read the sign. |
| Time to send a full 240 × 320 frame | Decides whether animations redraw the whole screen or only changed areas. | Time 100 full-screen fills. |
| Whether the Neo has a battery-backed clock chip | Radio schedules depend on the time. EchoPod's clock store supports a chip and also takes the time from echo-sync (`/.echo/clock.bin`). | Check whether `ClockStore.chip_answered` is ever true on the Neo; check the time survives power-off. |
| Button ladder values for vol ± and power on the Neo | Hold detection must work on all three. | Diagnostics screen. |

Write the results to `docs/neo-hardware.md`.

---

## 5. Interaction model

### 5.1 Rules

1. **Turning looks; OK acts.** The one exception is the Radio screen, where tuning is the action.
2. **One click, one step**, with a fixed orange pointer and content moving under it, on every screen.
3. **No press counting.** No double or triple presses anywhere. Each control is a single press or a single hold.
4. **Accidental turns never act.** With the screen off, the wheel does nothing, except change the volume within 1.2 s of a side-button tap (`docs/now-playing.md` section 9). On Home a single click springs back.
5. **Hold OK always goes home**, from any screen, with Home's pointer on where you came from. On Now Playing it also lets go of a grabbed control: changes already made stay, a change still waiting is dropped.

### 5.2 Controls

| Control | Screen on | Screen off |
|---|---|---|
| Turn the wheel | Move one step per click (per screen below) | Nothing |
| Turn the wheel within 1.2 s of a vol tap | Volume, one step per click (3 when fast) | Volume, the same |
| OK, tap (released before 450 ms) | Act on what's under the pointer | Play / pause |
| OK, hold (450 ms) | Go home | Nothing |
| Vol + / vol −, press | Volume one step up / down at once (0–50) | The same |
| Vol + / vol −, hold (700 ms) | Next song / back (previous song, or the start of this one after 3 s), on every screen including Radio. The volume goes back at 250 ms, when the hold pill shows. | The same |
| Power, tap | Screen off | Screen on, straight to Home with the pointer on Playing |

Details, timings and the hold pill: `docs/now-playing.md` section 9. There's no volume ramp and no seeking by holding; Now Playing seeks with its Position control.

### 5.3 Wheel speed

- A click that arrives when at least 5 clicks have happened in the last 350 ms is **fast**.
- On Radio and the Shelf, a fast click moves 2 steps. In the Library's A–Z lists a fast click jumps a letter (section 7.6); in its other lists it moves 4 rows.
- On the Shelf, fast clicks show the letter tab for 700 ms after the last fast click (section 7.4).

### 5.3.1 Wrapping round

- Home and every list (Settings, the Library, track lists, the Shelf, Bluetooth, Time and date, the station editor) loop round at both ends: turning on past the last item comes back to the first, and turning back past the first goes to the last.
- A step of more than one (a fast click) stops on the last or first item; the next click wraps. So a fast spin always shows you the end before it starts again.
- Moving a station in the editor doesn't wrap: the station stays inside the band order. Setting the Year in Time and date stays on Year instead of wrapping to Back.
- Now Playing's control dial already loops. Its grabbed Position, Queue and Shuffle/Repeat scales still stop at their ends (`docs/now-playing.md`), and so does the Radio band.

### 5.4 Motion

- Positions ease toward their target with `x += (target − x) · (1 − e^(−16·dt))`, snapping when within 0.002.
- Push and pop between screens slide sideways over 240 ms with a cubic ease-out (push moves left, pop moves right).
- If the measured frame time (section 4) can't hold this, prefer fewer intermediate frames over dropping the slide. Never block input on an animation.
- Respect a "Reduce motion" setting: no easing, no slides, no cover rotation.

---

## 6. Visual system

### 6.1 Palettes

Two palettes. Default follows the finish: Paper for the silver Neo, Ink for the black one. A setting chooses Paper, Ink or Auto, with Auto as the default; there's no way to detect the finish, so _Decide:_ Auto may just mean Paper.

| Token | Paper | Ink | Use |
|---|---|---|---|
| `bg` | `#ECE8DF` | `#151412` | Background |
| `ink` | `#1C1B19` | `#ECE8DF` | Main text, scale, played part of the progress bar |
| `mute` | `#66615A` | `#958F84` | Secondary text, minor ticks |
| `key` | `#3D3A35` | `#C2BDB3` | Setting names in the Settings and Library readouts and in Settings-style lists, a step darker than `mute` so the status reads clearly on the Neo's screen |
| `faint` | `#CBC5B8` | `#38352F` | Rest of the progress bar, dividers, arcs |
| `acc` | `#E4572E` | `#F0643A` | The pointer, playhead, warnings, live dot. Nothing else. |
| `selBg` | `#1C1B19` | `#ECE8DF` | Selected row band |
| `selInk` | `#ECE8DF` | `#151412` | Text on the band |
| `selMute` | `#B9B3A7` | `#5E594F` | Secondary text on the band |

Spines on the Shelf use each album's own colour (the main colour of its cover, computed during the rescan), with text in whichever of `#1C1B19` or `#ECE8DF` has more contrast.

### 6.2 Type

- One sans typeface for everything. _Decide:_ default Inter, which EchoPod already ships. The prototype's Type switcher compares Inter, Instrument Sans, IBM Plex Sans and Atkinson Hyperlegible on the real screen size; whichever is chosen must be under an open font licence.
- Small labels (status bar, counts, hints) are set in capitals at 9–10 px with 0.5–1 px letter spacing. The prototype uses a monospace face for these. _Decide:_ bundle an open monospace face as a small glyph pack, or use the sans with tabular figures. Default: the sans, to save flash.
- Sizes used: 30 (station name), 26 (home readout heading), 24 (selected home source), 15 (Now Playing title), 15 (list titles), 13–14 (rows), 11 (secondary), 9–10 (labels). Weights 400 and 500 (600 only for the alphabet scale letter).
- Text that doesn't fit ends in an ellipsis. Never scroll a title sideways to reveal it.

### 6.3 Shared elements

- **Status bar** (top 26 px): label left in small capitals, battery right. Home shows the time instead of a label. Left of the battery: its percentage (Settings, Battery %, on by default), then a play triangle or pause bars while a track is loaded.
- **Pointer**: an orange triangle (12 × 7 px) or a 2.5 px orange needle. Lists use a 7 px orange triangle at the left edge, centred on the selected row band.
- **Toast**: a pill in `selBg` with `selInk` text, centred near the top, 1.1 s.
- **Volume overlay**: a pill near the bottom, "VOL" and a bar showing 0–50, 1.2 s after the last change. On Now Playing the volume shows on the arc instead.
- **Covers**: square everywhere, drawn from EchoPod's 112 px and 56 px covers at their own size where possible (Now Playing 174 scaled from 112 with smooth scaling, `docs/now-playing.md` 2.1; Home readouts and the Radio card 46–56, the track list header 44). Round covers looked rough on the Neo's screen and were dropped.
- **Progress bar**: a 2 px line, played part `ink`, the rest `faint`, with a 2 × 8 px `acc` playhead.

---

## 7. Screens

Home is the root. Every other screen is pushed from Home or from a screen above it. Hold OK pops to Home.

### 7.1 Home

- **Selector**: a circle centred at (120, 430), radius 206, of which the top arc shows. Sources sit 30° apart. Labels at radius 176: the one under the pointer at 24 px in `ink`, its neighbours at 12 px in `mute`. Minor ticks every 7.5°, a major tick at each source. The scale is a loop: after Settings comes Library again, with no end-stop. Orange pointer fixed at the top. A row of dots near the bottom shows position.
- **Sources, in order**: Library · Shelf · Playing · Radio · Books · Podcasts · Settings.
  - Playing appears only when a track is loaded.
  - Books and Podcasts appear only when the card has some. Library is always there.
  - _Decide (phase 2):_ let people hide and reorder sources from Settings.
- **Two clicks per source.** A single click nudges the scale 30% of the way and rests there, still on its source (OK opens it); a click back returns it. The second click in the same direction moves to the next source. The selector wraps round in both directions, taking the short way.
- **Readout** (top half, y 28–160) for the source under the pointer:

  | Source | Readout |
  |---|---|
  | Playing | Square cover, title, artist · album, elapsed / length, format. Label: NOW PLAYING, NOW PLAYING · station name, or PAUSED. |
  | Radio | RADIO · ON AIR or TUNING, the station name large, the song on air and its artist, a small band with the needle and neighbouring station names. |
  | Shelf | The album where you left the Shelf: its cover in a small jewel case, with its title, artist and year beside it. |
  | Library | LIBRARY, the number of songs, artists, albums and playlists, and PLUS GENRES AND FOLDERS. |
  | Books / Podcasts | What's in progress and how far, or new episodes. |
  | Settings | Bluetooth, Equalizer, Sleep timer (counting down when set) and Battery. |

- **The readout only changes once the pointer settles** (220 ms after the last click), fading in over 180 ms. While the pointer is away from the readout's source, the readout dims to 30%.
- **OK** opens the source: Library → Library; Shelf → Shelf; Playing → Now Playing (and resumes if paused); Radio → Radio; Settings → Settings; Books / Podcasts → a toast until their screens are built.
- **On wake** the pointer rests on Playing, or Radio when nothing is loaded.

### 7.2 Radio

- **Header**: status RADIO · ON AIR when locked to a station, RADIO · TUNING otherwise. The nearest station's name at 30 px, faded by how clearly it's tuned. Below it, the station's description, or "Between stations".
- **The band**: ticks 9 px per click, a major tick every 5. Station names above their ticks; your own stations (playlists and ones you added) have a small square before the name. Ticks beyond the first and last station are drawn in `faint`. The needle is fixed at the centre. The names of the stations either side show below the band.
- **No frequency numbers anywhere.** Stations are named, not numbered.
- **Clarity**: with `d` = clicks from the nearest station, clarity `c = clamp(1 − (d − 0.12) / 2.2, 0, 1)`. One click off is about 0.6, two is about 0.15.
- **Card**: a square cover of the song on air with a progress bar under it, the title and "artist · joined m:ss in". Below clarity 1 the cover is overlaid with moving noise in proportion. Below 0.35 the card says "Static / Nearest is …".
- **Sound**: static gain `(1 − c) · 0.3`; station audio gain `c^1.5 · 0.9` (section 8.5).
- **Hint line**: "OK tunes in · hold OK for home" when locked, "OK snaps to the nearest station" otherwise.
- **Bottom**: an arc centred at (120, 452), radius 168, with ticks every 3.75° (a longer one every 4, one per click) that **turn with the physical wheel**, and a fixed orange tick at the top.
- **Turning** moves the needle one click (two when fast) between the first station − 4 and the last station + 4.
- **OK**: between stations, snaps to the nearest one. On a station, tunes in: Now Playing opens with that station, live.
- **Leaving Radio** (hold OK or power) while locked on a station keeps that station playing, live. Leaving while between stations keeps whatever was playing before, paused.
- Entering Radio pauses the current album or playlist; the radio takes over the sound.

### 7.3 Now Playing

Specified in `docs/now-playing.md`: a plain resting screen with a 174 px square cover, and a function dial that rises from the bottom when you turn the wheel (Play/Pause, Position, Queue, Shuffle/Repeat, Favourite). It replaces the earlier cover preview and seeking by holding vol ±.

### 7.4 Shelf

- All albums, A–Z, as a **CD rack** seen from the front. Status label "SHELF · A–Z · N ALBUMS".
- **Centre case**: a jewel case, 160 px square, facing the viewer at x 46–206 with its vertical centre at y 120. The cover sits 5 px inside a clear plastic frame (the background lifted toward white, with a darker 1 px outline), and a soft glare streak crosses it diagonally. On its left is the hinge, 12 px of the black tray (`#161618`) with a bright outer edge, a soft shine and a clear knuckle at the top and bottom, flush with the case. Covers are drawn with smooth scaling at rest and while turning.
- **The rest of the rack**: the albums either side show only their spine, as on a real shelf: 16 px in the album colour (lifted so it never reads as black) with 3 px black tray ends. There is a 6 px gap between the hinge and the first spine and 8 px between spines (each step moves 24 px and shrinks 8 px). About one and a half albums show on each side.
- **Turning**: each click moves the whole rack one album. The case leaving the centre turns away into a spine as it slides out, and the next one turns to face you; the glare fades as a case turns. On Ink, covers get a short reflection under them.
- Under the rack: title (15 px), "artist · year" (12 px, `mute`) and "N OF M" (11 px). Nothing else, so the covers get the attention.
- **Fast spin** shows a letter tab: a 30 px `acc` circle on the cover's top-left corner with the selected album's first letter (# for titles that don't start with a letter). It disappears 700 ms after the last fast click.
- **OK opens the case**: the lid, frame and cover together, swings open on its hinge toward the viewer and on round to 115°, while the case slides 34 px right so the whole lid stays on screen (560 ms, eased). The open lid shows the inside of the booklet: a paper page tinted with the album's colour, a heading and four lines, inside the plastic frame, with the hinge between it and the tray. The tray shows a silver disc on black and slides over the spines to its right; the lid covers the spines to its left. Then the album's track list slides in. Reduce motion skips the animation. The wheel does nothing while the case opens.
- **Smoothness**: the rack draws from small 56 px covers while it moves; the full 112 px cover loads only once the wheel rests, and at most one small cover loads per click.
- Home remembers where you left the Shelf.

### 7.5 Album track list

- **Header**: square cover, title, "artist · year" (or "Playlist · in your order"), and "n TRACKS · m MIN · format".
- **Rows**: track number, **song title first**, length on the right. An orange dot marks the one playing. Fixed pointer band at y 150.
- **Order**: albums in disc then track number from the tags. Never shuffled, never by file name unless the tags are missing.
- **Back**: the list starts with a "‹ Back" row and opens with the pointer on the first track under it. OK on Back returns to the Shelf on the same album; the hint then reads "OK GOES BACK · HOLD OK FOR HOME". The status label and the summary count tracks, not the Back row.
- **OK** plays from the track under the pointer, opening Now Playing.

### 7.6 Library

Every way into the music, as plain lists in the same style as Settings (tall rows, fixed pointer band, orange triangle).

- **Menu**: Songs, Artists, Album artists, Albums, Genres, Playlists, Folders, each with its count on the right (Folders has none). Label: LIBRARY.
- **Lists below it**: Songs (every song, A–Z by title, "artist · album" and length), Artists / Album artists / Genres (name and "n ALBUMS"), Albums ("artist · year"), Playlists (name and "n SONGS", from `.m3u`/`.m3u8` files), and Folders, the card's own folders and files like a file manager (subfolders first with "n FOLDERS · n SONGS" and ›, then its files, named by file). A top folder that holds only one folder is skipped.
- **Drilling in**: an artist, album artist or genre opens its albums; an album or playlist opens its songs; a folder opens its contents. Up to 8 levels deep.
- **Back**: every list below the menu starts with a "‹ Back" row, and opens with the pointer on the first item under it. OK on Back returns one level, to where you were. Hold OK still goes home from anywhere.
- **Label**: the list's name and count, e.g. ARTISTS · 30. **Hint**: OK PLAYS · HOLD OK FOR HOME on lists of songs, OK OPENS · HOLD OK FOR HOME otherwise.
- **OK on a song** plays that list in order from that song and opens Now Playing (status ALBUM · title, PLAYLIST · name, FOLDER · name, or the list's name). OK on the song already playing just opens Now Playing.
- The song playing is marked with an orange bar at the row's left edge.
- **Fast spin**: in the A–Z lists (Songs, Artists, Album artists, Albums, Genres) each fast click jumps to the first item of the next letter, or back to the start of this letter and then the one before. A 30 px `acc` letter tab shows at the right of the pointer band until 700 ms after the last fast click. Letters follow the sort (a leading "The" is skipped); anything before A or outside A–Z shows as #. Other lists move 4 rows per fast click.
- Each playlist is also a Radio station (section 8.2).

### 7.7 Settings

- A fixed pointer list. Rows: **Radio stations** ("n of m on"), Equalizer, Sleep timer, Bluetooth, Battery (info only), Battery % (the number in the status bar), then the engine's existing settings that still apply (screen timeout, Auto off, brightness, Reduce motion, palette, typeface if more than one ships, date & time, rescan, about). **Time and date** opens a list of Hour, Minute, Day, Month and Year under a Back row: OK takes hold of a field, the wheel changes it (wrapping, with the day kept inside the month), OK sets the clock chip and moves to the next field. **Clock** switches between 24-hour and 12-hour.
- **OK** changes the value under the pointer, or opens its screen.
- **Sleep timer** cycles Off → 15 → 30 → 60 min. When it ends, playback pauses and a toast says so.

### 7.8 Radio stations editor

All four screens are fixed pointer lists whose first row is "‹ Back", with the pointer starting on the row below it.

1. **Radio stations**: every station in band order, hidden ones included. Each row: name, "AUTOMATIC / YOUR PLAYLIST / ADDED BY YOU · length", and On or Off on the right. The last row is "+ Add a station".
2. **Station actions** (OK on a station): Hide from the band / Show on the band; Move; Remove (only for stations you added).
   - Hiding the last visible station is refused with a toast.
   - **Move** returns to the list with that station marked in orange. Turning slides it up and down the order (the band reorders live), and OK drops it.
3. **Add a station**: Genre, Decade, Artist, each with "n ON THE CARD".
4. **Pick**: every value in the library for that kind, with how much music it has. Values already on the band or with too little music are dimmed and refused with a toast. Choosing one creates the station, puts it at the end, and goes straight into Move so you place it.

- Station names are automatic ("Jazz", "1990s", the artist's name); there's no typing.
- **Minimum music for a station** is `MIN_STATION_SECONDS`, default 3600. The prototype uses 25 minutes only because its sample library is small.
- If tuned to a station when the band changes, stay tuned to it. If it was hidden or removed, snap to the nearest remaining station.

### 7.9 Screen off and wake

- Screen off by the power button or the screen timeout. Music carries on.
- **Dim first**: 5 s before the screen timeout (half the timeout if that is shorter) the backlight drops to the lowest brightness. Any key brings it straight back and still does its job.
- **Auto off** (Off, 1, 5 or 10 min; default 5): turns the player off after that long with nothing playing and no key pressed. Never while playing or on USB power. A finished sleep timer pauses, so Auto off then turns the player off.
- While the screen is off, screens don't animate and the board sleeps between key and audio checks.
- While off: OK plays and pauses, tapping vol ± changes volume, holding vol ± skips tracks, and the wheel does nothing except change the volume within 1.2 s of a vol tap.
- **Never turn the player off while music is playing** (EchoPod's Auto off already behaves this way; keep it).
- Waking always shows Home with the pointer on Playing. There is no unlock gesture.

---

## 8. Radio engine

### 8.1 What a station is

A station has a stable id, a name, a kind (automatic, playlist, custom), a rule or a list of tracks, a hidden flag, and a position in the band order.

### 8.2 Default stations

Each appears only if it has at least `MIN_STATION_SECONDS` of music. Band order, left to right:

1. **Everything**: the whole library.
2. **Each playlist**, in name order.
3. **Favorites**: every favourite song (hook E11) plus every song on a favourite album (EchoPod's favorites), each once.
4. **Genres**: the largest few genres from the tags, up to `MAX_GENRE_STATIONS` (default 3).
5. **Decades**: one per decade from the year tags, up to `MAX_DECADE_STATIONS` (default 3, the largest).
6. **Forgotten**: albums last played more than 180 days ago (needs listening history).
7. **Unplayed**: tracks never played.
8. **Late night**: tracks you've mostly played between 22:00 and 04:00. Appears only once the listening history covers at least 14 days. Needs a working clock.

Cap the visible band at `MAX_STATIONS` (default 10). Stations past the cap start hidden.

### 8.3 Membership index

Building the list of a station's tracks on the fly is too slow for big libraries, and keeping it in RAM doesn't fit (20,000 track ids alone would be 80 KB).

- At the end of a rescan, and when a custom station is created, write each station's member track ids to the card: `/.neodial/radio/<station id>.bin`, with a small header (format version, library generation, count) and a CRC.
- Rebuild a station's file when the library generation changes. Do it in the background with a progress note in the station list; the station is unavailable until its file exists.
- Station definitions, order and hidden flags live in `/.neodial/radio/stations.bin`. Version it like EchoPod's other save files.

### 8.4 Schedule

The schedule must give, for any wall-clock time, which track is playing and how far in, without storing a playlist in RAM.

- **Day-based**: each station's schedule restarts at local midnight. For day `D` and station `S`, the play order is a pseudo-random permutation of the station's member indices `[0, M)`, seeded from `hash(S.id, D)`.
- **Permutation**: a keyed bijection over `[0, M)` (for example a 4-round Feistel network on the next power of two, with cycle-walking). It must not materialise the list.
- **Now**: walk the permutation from index 0, adding each track's duration (from the library) until the running total passes the seconds since midnight. The track found and the remainder are what's playing. This walks at most one day of tracks, a few hundred reads through the library's block cache. It happens behind the static (8.5), so a delay of up to about 300 ms is fine. Cache the last position per station so the next lookup continues from it.
- **No artist twice in a row**: while walking, if the next track has the same artist as the previous, swap it with the one after. Do this in the walk itself, so it's deterministic.
- **Live vs time-shifted**: a station is live while it follows the schedule. Pausing, seeking, skipping, or playing a song from Now Playing's Queue makes it time-shifted: it then plays on in schedule order from where it is, until you tune in again.
- **Without a working clock**: use EchoPod's clock store (chip or the time from echo-sync). If neither has ever set the time, use a monotonic clock saved across power-offs; the schedule still moves forward while the player is on.

### 8.5 Static and tuning sound

- While the needle isn't locked on a station, the output is band-passed white noise (centre about 2.4 kHz, Q about 0.6) at the static gain from 7.2.
- **Don't start a decoder for every station the needle passes.** Start tuning in only when the needle has rested on a station for 250 ms. Until audio is ready, keep playing static. This hides the schedule lookup, the file open and the seek.
- Nice to have: while partly tuned, mix the station's audio under the static by clarity. It needs mixing on core 0 and may cost too much at high sample rates; skip it if so, and fall back to static only until locked.
- The noise is generated on core 0 into the same output path as decoded audio, so it also goes to Bluetooth.
- _Measure_: CPU cost of generating and mixing noise at 44.1, 96 and 192 kHz.

### 8.6 Wheel click sound

- No click sound. An optional 6 ms tick on each click (Settings → Wheel clicks) shipped in 1.0 and was removed: it caused audio problems on the player.
- Only while the output is already running. Don't wake the DAC for it.

### 8.7 Stations file (phase 2)

A text file, `/.neodial/stations.txt`, read at start. Each block names a station and gives rules; it overrides the on-player edits for the stations it names. Proposed form:

```
[Morning coffee]
genre = Jazz, Soul
years = 1990-2009
not artist = Kessel

[Loud]
favorite = yes
```

echo-sync could write it from a proper interface. Out of scope for the first release; keep `stations.bin` able to hold what this file can express.

---

## 9. Loudness ring (dropped)

The loudness ring (a per-song loudness shape drawn around a round cover, recorded as you listen) was built and then removed. Covers are square and Now Playing shows a plain progress bar (6.3, 7.3). Nothing is captured while playing and no rings file is written; a `/.echo/rings.bin` left by earlier test builds (4 MB) is unused and can be deleted.

---

## 10. What reviewers say the stock firmware is missing

Every one of these is a requirement.

| Complaint | Requirement |
|---|---|
| No gapless playback | Gapless always on (EchoPod already does it). |
| Album tracks play out of order; folders aren't alphabetical | Disc and track number from tags; natural sort for names and folders; never file system order. |
| Titles shown after artist and album | Song title first in every list. |
| No fast scroll or alphabet jump in long lists | Fast-spin speed-up and the letter tab (7.4). |
| Press counting for skip and previous; turn-to-unlock | No press counting, no unlock gesture (5.1, 7.9). |
| No previous-track button | Hold vol − on any screen, screen on or off (5.2). |
| Shuffle is hidden; no shuffle by genre | Everything and genre stations on Radio (8.2). |
| Lock screen doesn't show the song | Waking shows Home on Playing with the song. |
| Turns off while playing | Never auto-off during playback. |
| No custom EQ | EchoPod's 7-band Custom EQ. |
| Slow scans, reboot loops after adding music | EchoPod's rescan with progress; never reboot on a bad file, skip and log it. |
| Battery below the claimed 12 hours | Screen timeout default 20 s (_Decide_), dim before off, the lowest CPU clock that keeps up while the screen is off. _Measure_ battery life. |
| M3U, AIFF not supported | M3U/M3U8 via EchoPod. AIFF: _Decide_. |

Not fixable in firmware: Bluetooth codecs, no balanced output, no directional clicks on the wheel, the sound of the buttons and wheel.

---

## 11. Settings and saved state

- Settings the engine already owns stay in the engine's files: volume, equalizer, shuffle and repeat, Bluetooth devices, clock, screen timeout, brightness. Song favourites go in `/.echo/song_favorites.bin` (E11).
- NeoDial's own settings go in `/.neodial/settings.bin`, versioned like the engine's save files: palette (Auto / Paper / Ink), Reduce motion, typeface if more than one ships, Home source order and hidden sources (phase 2).
- NeoDial's other files: `/.neodial/radio/stations.bin`, `/.neodial/radio/<id>.bin`.
- Remember across power-off: the Home source, where the Shelf was, the tuned station and needle position, what was playing and where (EchoPod's resume), and the Radio live / time-shifted state.

---

## 12. Performance and memory

- No heap. On the device, the engine plus NeoDial's interface must fit the static RAM budget the engine sets for the app (`ECHO_APP_RAM_BUDGET_BYTES`, 128 KB today). NeoDial replaces EchoPod's screens, so it gets their share, not extra. Report static RAM use in every NeoDial PR.
- No per-station track lists in RAM (8.3).
- Redraw only what changes where you can: the band and needle on Radio, the progress bar on Now Playing, the moving rows in lists. Full redraws during screen slides only.
- Precompute what doesn't change: the sin/cos table for the selector angles, per-row arc lookups for the curved scales.
- Input must never wait for drawing. Clicks during an animation retarget it.

---

## 13. Milestones

Each milestone works in the simulator first (`neo-sim`, 240 × 320 upright, the mouse wheel or trackpad and the arrow keys as the wheel, Enter as OK, `+`/`−` as vol, `P` as power), then on the device.

**M0: Neo in echopod, and measurements** (all in echopod)
- E1 and E2: `ECHO_BOARD=neo` and `neo-sim`, NeoPod's board code moved across by hand and credited, Neo image packaging and the flasher.
- EchoPod's own interface runs upright on the Neo, plays FLAC gaplessly, the wheel scrolls lists, OK selects.
- `docs/neo-hardware.md` in echopod has every _Measure_ value from section 4.
- Done when: a flashed Neo boots echopod's build, plays an album in order without gaps, the measured values are in the doc, and the Echo Mini build and tests are unchanged.

**M0.5: NeoDial repo** (echopod: E3, E4, E5; NeoDial: bootstrap)
- echopod: the engine-only build, the `src/app` split, wheel gestures. EchoPod behaves exactly as before.
- NeoDial repo created with echopod as a submodule, a `neo-sim` build that shows a blank NeoDial Home, the device build, CI and the scheduled job from 3.2.
- Done when: NeoDial's simulator and device builds both start, and NeoDial's CI passes against the pinned engine.

**M1: NeoDial shell, input and Home** (NeoDial)
- Wheel clicks with `WHEEL_STEPS_PER_CLICK`, direction, speed detection; OK tap and hold; vol tap and hold; power.
- Palettes, type sizes, status bar, toasts, volume overlay, slides.
- Home with the selector, two clicks per source, springing back, the settle delay and fade, and readouts for Playing, Shelf, Settings.
- Done when: every row of the controls table (5.2) does what it says, in the simulator and on the device.

**M2: Now Playing, Shelf, track lists, Library** (echopod: E6; NeoDial: the rest)
- Now Playing with the function dial (`docs/now-playing.md`), and the side buttons' tap, tap-then-turn and hold on every screen. Needs E11 for song favourites.
- Shelf with fixed pointer, album colours from the rescan, alphabet scale.
- Album track lists, the Library (7.6).
- Done when: a 500-album library scrolls at one album per click at full speed, the alphabet scale appears on fast spins, and every list puts the title first in tag order.

**M3: Radio** (echopod: E7, E8, E9; NeoDial: the rest)
- `src/radio` with unit tests: permutation is a bijection; schedule is deterministic for a station, day and time; no artist twice in a row; walking is bounded.
- Membership index files, built after rescan.
- Radio screen, clarity, static, the 250 ms tune-in rest, keeping the station when leaving.
- Home Radio readout.
- Done when: two players with the same card and time play the same song at the same point on the same station, and passing through six stations quickly starts no decoder.

**M4: Loudness rings** (dropped)
- Built, tried on the device, then removed: round covers with rings looked rough on the Neo's screen, and capturing loudness cost CPU on every frame. Square covers and a plain progress bar replace them.

**M5: Settings and the station editor** (NeoDial)
- Settings rows, sleep timer, palette.
- The four editor screens, `stations.bin`.
- Done when: hiding, moving, removing and adding stations persists across power-off and the band matches the list.

**M6: Polish and power** (NeoDial, plus any power work in echopod)
- Screen timeout and dimming, wake to Playing, screen-off controls.
- Redraw budgets, Reduce motion, battery test.
- Done when: an 8-hour playback test with the screen mostly off passes, and no screen drops below the frame rate measured in M0 when turning at full speed.

---

## 14. Testing

- **echopod:** every hook comes with unit tests in the engine's style (`ctest --preset dev`), and the Echo Mini build and tests must stay green.
- **NeoDial:** unit tests for `radio`, for Now Playing's input logic (`docs/now-playing.md` section 13), and for the input timing (tap vs hold, fast detection, Home's two-click rule and spring-back). CI against the pinned engine on every push, and the scheduled build against echopod's `main` (3.2).
- Simulator: every screen in the prototype reachable, with the same behaviour. Compare by eye against `dial-prototype.html` side by side.
- Device: the M0 measurements, then each milestone's "done when" on a real Neo.

---

## 15. Open questions

1. Wheel clicks per turn and transitions per click (M0). Home's two clicks per source and Radio's 9 clicks between stations may need tuning after.
2. Clock chip on the Neo (M0). Late night depends on it.
3. Typeface, and whether to ship a monospace face for labels (6.2).
4. Mixing station audio under static at high sample rates (8.5).
5. AIFF support.
6. Name: NeoDial (decided 2026-12-05).
7. Whether EchoPod's own interface ships as a Neo release once E1 lands, or the Neo board exists in echopod only for NeoDial.
8. Whether NeoPod's author wants to join the echopod Neo work, and what happens to NeoPod.
9. A neutral name for the engine, only if a third device ever shares it.
10. Now Playing's own open questions: `docs/now-playing.md` section 14.

---

## Appendix A: prototype constants

| Constant | Value |
|---|---|
| OK hold → home | 450 ms |
| Vol hold → skip | 700 ms (pill and volume back at 250 ms) |
| Fast spin | ≥ 5 clicks within 350 ms |
| Alphabet scale stays | 700 ms after the last fast click |
| Home: clicks per source | 2 |
| Home: nudge springs back after | 400 ms |
| Home: readout settles after / fades in over | 220 ms / 180 ms |
| Screen slide | 240 ms, cubic ease-out |
| Easing | `1 − e^(−16·dt)` per frame |
| Radio: clicks between stations | 9 |
| Radio: clarity | `clamp(1 − (d − 0.12) / 2.2, 0, 1)` |
| Radio: static gain / station gain | `(1 − c) · 0.3` / `c^1.5 · 0.9` |
| Radio: tune-in rest | 250 ms (not in the prototype) |
| Minimum music per station | 3600 s (prototype: 1500 s) |
| Volume steps | 0–50 |
| Now Playing constants | `docs/now-playing.md` section 12 |
| Sleep timer | Off, 15, 30, 60 min |

## Appendix B: strings

Status labels and hints are in capitals; everything else in sentence case. Use these strings as they are:

- RADIO · ON AIR, RADIO · TUNING, Between stations, Static, Nearest is {station}, OK tunes in · hold OK for home, OK snaps to the nearest station
- NOW PLAYING, PAUSED, {STATION} · LIVE, {STATION} · TIME-SHIFTED, ALBUM · {TITLE}, PLAYLIST · {NAME}. Now Playing's own strings and the hold pill: `docs/now-playing.md` section 11.
- SHELF · A–Z · {n} ALBUMS, PLAYED {n}× · LAST {MONTH}, NEVER PLAYED
- {n} TRACKS · {m} MIN · {FORMAT}, Playlist · in your order, OK plays from here · hold OK for home
- PLAYLISTS · {n}, FROM .M3U FILES ON THE CARD, EACH ONE IS ALSO A RADIO STATION
- ‹ Back, + Add a station, AUTOMATIC, YOUR PLAYLIST, ADDED BY YOU, Hide from the band, Show on the band, Move, Remove, TURN TO MOVE · OK TO DROP, ALREADY ON THE BAND, TOO LITTLE FOR A STATION
- Toasts: Already home, Hidden from the band, Back on the band, Placed, Removed, Keep at least one station, Needs {n} min of music, Turn to place it, OK to drop, Sleep timer ended
