# NeoDial: Now Playing function dial

The spec for the Now Playing screen and the side buttons. It sits next to `SPEC.md`, and `prototype-now-playing.html` has this screen built: open it, press **Playing**, and turn the wheel.

- Where this file and the prototype disagree, this file wins. The prototype still has seven stops (Volume and Album included), a 0–30 volume scale, one heart per song kept in memory, 3 s idle, and OK to confirm every change; this file changes all of those.
- Where this file and `SPEC.md` disagree, this file wins. Section 0 lists what has already been changed in `SPEC.md` to match.

Each design point is marked:

- **Agreed**: Basil decided it. Don't change it without asking.
- **Default**: picked to fill a gap. It's fine to question it.
- _Measure_: only the device can answer it. Keep it as a named constant and report the value.
- _Open_: not decided yet (section 14).

---

## 0. What changed in SPEC.md

These were folded into `SPEC.md` on 2026-12-04:

| SPEC.md | Change |
|---|---|
| 5.1 rule 4 | The wheel does nothing with the screen off, except for volume right after a side-button tap (section 9). |
| 5.1 rule 5 | Hold OK still always goes home. On Now Playing it also lets go of a grabbed control: changes already made stay, a change still waiting is dropped. |
| 5.2 | Tap = volume step and hold = skip, on every screen including Radio and with the screen off. Tap then turn = volume. No volume ramp, no seeking by holding. The _Decide_ under the table is closed. |
| 6.2, 6.3 | Now Playing title size, the 174 px cover, the volume overlay showing 0–50. |
| 7.3 | Replaced by a pointer to this file. |
| 7.9 | Screen off: tap then turn changes the volume. |
| 8.2 | Favorites station: favourite albums and favourite songs. |
| 3.3 | New hook E11, song favourites. |
| 10, row "No previous-track button" | Hold vol − on any screen, screen on or off. |
| 13, M2 | "Now Playing with the function dial". |
| 15 | Question 4 closed; question 5 (rings) removed. |
| Appendix A | Seek, ramp and preview rows removed; points to section 12 here. |
| Appendix B | Now Playing strings point to section 11 here. |

---

## 1. The idea

The resting screen is a plain, traditional Now Playing: a big square cover, a progress bar, the song and the times. **Turning the wheel raises an arc of controls from the bottom of the screen**, like the top edge of the physical wheel showing through. The arc loops under a fixed orange pointer, one control per click.

- The pointer starts on Play/Pause, so OK still pauses straight away.
- Turn to another control and press OK to **grab** it. The arc becomes that control's own scale, and **turning changes it: there is nothing to confirm** (Agreed 2026-12-04).
- **Stop turning and it lets go by itself**, and the arc sinks. OK lets go at once.
- Queue is the one control that waits for you: turning only browses the songs, and OK plays the one you're on.
- Stop turning without grabbing anything and the arc sinks away.
- Hold OK goes home, as everywhere.

The side buttons do volume and skipping on every screen: tap for a volume step, tap then turn for a bigger change, hold for the next or previous song.

---

## 2. Resting screen (Agreed)

No arc and no hint. Sizes are pixels on the 240 × 320 screen.

| Element | Spec |
|---|---|
| Status bar | As every screen (SPEC 6.3): ALBUM · {TITLE}, PLAYLIST · {NAME}, or {STATION} · LIVE / TIME-SHIFTED with the orange dot while live and playing. Battery on the right. |
| Cover | **Square**, 174 × 174, centred at (120, 117), so x 33–207 and y 30–204. No rounding, no rotation. |
| Progress bar | x 14 to 226 (212 px), centred on y 222, 3 px tall. Unplayed in `faint`, played in `ink`. Playhead: a 2 × 12 orange line at the played end. |
| Title | Medium 15, `ink`, centred, baseline 268, ellipsis past 222 px. |
| Artist · album | Regular 12, `mute`, centred, baseline 285, ellipsis past 222 px. |
| Times row | Baseline 310, regular 11, `mute`. Elapsed on the left (x 14), the format in the centre ("MP3 320"), remaining on the right ("-7:07"). While paused, the centre says PAUSED in `acc`. |

**Discovery (Agreed):** nothing on the resting screen hints at the arc. It's a wheel; people will turn it.

### 2.1 Cover (Agreed: scale up, judge on the device)

- The cover is EchoPod's 112 px cover scaled to 174 px with smooth (bilinear) scaling.
- Scale while drawing the strips, from the cover in the cover cache. **Don't keep a 174 px copy**: it would be 60,552 bytes, nearly half of the app's 128 KB RAM budget (SPEC 12). The cover only redraws when it changes or slides.
- SPEC 7.3 recorded that scaling looked soft or blocky in an earlier build. This is a second try with smooth scaling; judge it on the device. If it still looks soft, the next step is a rescan that stores larger covers (_Open_, section 14).
- _Measure_: time to draw the scaled cover. If Queue slides drop frames, draw the neighbours at 1:1 (112 px is close to their 60% size of 104 px).

### 2.2 Type (Agreed: round to existing fonts)

NeoDial ships regular 11 and 12 and medium 15 and 24. Every size in this file uses the nearest of those, plus **one new small-capitals font** (about 10 px, medium) for the arc's name line, hint line and scale numbers. No other fonts are added.

The first device build (V221) uses regular 11 for those lines: the Now Playing faces window is full and the code window has about 4 KB left. The name line is 222 px wide so a mode name like SHUFFLE ALBUMS isn't cut.

---

## 3. The arc

### 3.1 Showing and hiding

- **The first click only raises the arc** (Agreed). The pointer is on Play/Pause and nothing moves. The next clicks move between controls.
- The arc rises 92 px from below the screen using the standard easing (SPEC 5.4) and sinks the same way.
- **Idle (Agreed): 2 s.** With no control grabbed and no turn for `ARC_IDLE_MS`, the arc sinks and the pointer slides back to Play/Pause as it goes. _Measure_ on the device: if 2 s feels rushed, go back to 3 s.
- **A grabbed control lets go by itself too** (Agreed 2026-12-04): after `GRAB_IDLE_MS` without a turn (`QUEUE_IDLE_MS` for Queue, where you're reading titles), it lets go and the arc sinks. Whatever it already changed stays changed; a Queue song you were only looking at isn't played. Nothing on the arc can leave you stuck.
- **The release never surprises you** (Default): over the last `RELEASE_FADE_MS` before a grabbed control lets go, its scale and hint line fade to 40%. Any turn brings them back and restarts the timer.
- Leaving the screen, the screen turning off (by the power button or the screen timeout, Agreed), or a skip from the side buttons drops the arc at once, letting go of anything grabbed. Changes already made stay; a change still waiting is dropped.

### 3.2 Geometry (Default, from the prototype)

All y values are for the arc fully raised; add the slide offset while it moves.

| Part | Spec |
|---|---|
| Panel | A `bg` fill from y 234 to the bottom. It covers the title, the artist and the times, but leaves the cover and the progress bar visible. |
| Arc line | A circle centred at (120, 672) with radius 400, so its top is at y 272. Drawn ±24° either side of the top in `faint`, 1 px. |
| Pointer | Orange triangle, 11 px wide and 7 px tall, its tip at (120, 269), fixed. |
| Name line | Above the pointer, baseline 253, in the small-capitals font, `ink`, centred, ellipsis past 188 px (section 3.4). |
| Stops | Spaced 9° apart, about 60 px, on radius 383 (5 px lower for the icon centre). The stop under the pointer is an 18 px icon in `ink`; the others are 13 px in `mute`. Opacity by distance from the centre: `clamp(1.4 − |x − 120| / 90, 0, 1)`, so you see the selected stop and one either side. |
| Ticks | A 6 px tick in `mute` on the arc at each stop, and 3 px ticks in `faint` every 3° between them. |
| Hint line | Baseline 316, small-capitals font, `mute`, centred. Shown while a control is grabbed (Agreed: keep the hints), and on a disabled stop. |

### 3.3 Stops (Agreed)

Five stops. The arc loops; turning right (clockwise) goes:

**Play/Pause → Position → Queue → Shuffle/Repeat → Favourite →** back to Play/Pause.

So one click right of Play/Pause is Position, and one click left is Favourite. Every stop is at most two clicks from Play/Pause.

Volume is not a stop: it's on the side buttons (section 9). Album is not a stop: Queue picks songs, and the Shelf and Library open albums.

| Stop | Icon | Name line | OK |
|---|---|---|---|
| Play/Pause | The action OK will take: two bars while playing, a triangle while paused | PLAYING while playing; PAUSED in `acc` while paused (Agreed 2026-12-04) | Pauses or plays. The arc stays up and its idle timer restarts. |
| Position | A line with an upright marker on it | POSITION | Grabs it (4.1) |
| Queue | Three short lines, each with a dot | QUEUE | Grabs it (4.2) |
| Shuffle/Repeat | The current mode (4.3) | SHUFFLE / REPEAT · {MODE} | Grabs it (4.3) |
| Favourite | A heart, filled when the song is a favourite | FAVOURITE, or FAVOURITE · ON | Toggles it at once (section 5) |

Icons are simple strokes and fills in the current colour. _Open_: the final icon set.

### 3.4 Name line on Play/Pause (Agreed)

With the pointer on Play/Pause, the name line says what the player is doing: PLAYING, or PAUSED in `acc` (Agreed 2026-12-04). The arc covers the times row's PAUSED, and a song title there was confusing next to a Play/Pause control. The icon still shows what OK will do.

---

## 4. Grabbed controls

**The arc is always a scale under the fixed pointer; grabbing a control swaps which scale it shows** (Default). The name line shows the value, and the hint line says what will happen.

- **Live (Agreed 2026-12-04):** turning changes the control, with no OK to confirm. Position and Shuffle/Repeat act once the wheel **rests** for `SETTLE_MS`, so passing over a value on the way to another doesn't act on it. Queue only browses; OK plays (4.2).
- **Let go by stopping (Agreed 2026-12-04):** after `GRAB_IDLE_MS` without a turn, the control lets go and the arc sinks.
- **Let go now:** OK. A change still waiting for `SETTLE_MS` happens at once. The pointer springs back to Play/Pause (sliding the short way round the loop), and the arc stays up with its idle timer restarted.
- **Undo by turning back:** every scale has a start mark, where things were when you grabbed it. Resting back on it puts things back as they were.
- **Leave:** hold OK goes home. What already changed stays changed; a change still waiting is dropped.

### 4.1 Position

- **Live (Agreed 2026-12-04):** turning moves a marker on the progress bar. When the wheel rests for `SETTLE_MS`, the music jumps to the marker and keeps playing. Turning again moves the marker on from there.
- **Step (Agreed, iPod-style with a cap):** one click moves `min(length / SEEK_TICKS, SEEK_MAX_S)`, with `SEEK_TICKS` = 24 (Agreed for now; _Measure_ the wheel's clicks per turn and match it) and `SEEK_MAX_S` = 30 s. A fast click (SPEC 5.3) moves 3 steps. The marker stays between 0 and the last second of the song.
- **Start mark:** the steps count from where the song was when you grabbed Position, and the scale marks that spot.
  - Resting on it after a jump jumps back there, so turning back undoes a jump.
  - Resting on it before any jump does nothing, so the music doesn't jump back by the seconds that passed.
- **Progress bar while grabbed:** the marker is an orange line, 2.4 × 14, with an orange triangle (10 × 5) above it. The real playhead is a 2 × 10 `ink` line and keeps moving; after a jump the two meet.
- **Scale on the arc:** the song's timeline, one tick per step, 3.2° apart. Every 3rd tick is longer and labelled with its time. 13 px `ink` end ticks at the start and end, the start mark in `acc`, and an `ink` dot where the song is playing now.
- Name line: POSITION · {marker time} · {+ or − difference from the playhead}, or POSITION · {time} once they meet. Hint line: STOP TURNING TO JUMP while the marker is away from the playhead.
- OK jumps at once if a jump is waiting, and lets go. On a station, a jump makes it TIME-SHIFTED.
- If the song changes while Position is grabbed (it ended, for example), let go, dropping a jump that was waiting.

### 4.2 Queue

- **Order (Agreed): what will actually play.**
  - Turning right: Up Next songs first, then the play queue in its real order (shuffled when Shuffle is on).
  - Turning left: what played before, in the same order the player would go back through.
  - The scale stops at the first and last song; with Repeat all it doesn't wrap on the arc (Default).
  - On a station, only the next 5 songs; turning left stops at the current song (Default).
- **Start mark:** the current song (PLAYING NOW).
- **In an album (Agreed):** the arc shows track numbers (01, 02, …) instead of covers, 9° apart, and the big cover stays still. Every cover in an album is the same art, so a cover slide would show nothing new.
- **In a playlist or on a station:**
  - The big covers slide sideways, 150 px per step, with neighbours at 60% size.
  - While Queue is grabbed, slices of the neighbouring covers show at the screen edges.
  - Neighbours are drawn only while Queue is grabbed or a slide is moving.
  - The arc shows a small square cover for each song, 9° apart: 18 px under the pointer, down to 12 px.
- Name line: QUEUE · PLAYING NOW on the current song; NEXT {n} · {TITLE} or EARLIER {n} · {TITLE} otherwise.
- Hint line: TURN TO PICK A SONG on the current song; OK PLAYS IT otherwise.
- **Turning only browses** (Agreed 2026-12-04). Changing song on every click would be jarring, so Queue is the one control that waits for OK.
- **OK on another song plays it** from its start, with no Play now / Play next / Back question (Agreed 2026-12-04). The covers finish their slide, the control lets go, and on a station it becomes TIME-SHIFTED.
- **OK on the current song** lets go.
- **Stop turning** for `QUEUE_IDLE_MS` and it lets go with nothing played: the covers slide back to the playing song and the arc sinks.
- **Play next isn't on this screen** (Agreed 2026-12-04). Songs already in Up Next still show first in the order.

### 4.3 Shuffle/Repeat (Agreed: one stop, five modes)

- **Modes, in scale order, 12° apart:** Off, Shuffle songs, Shuffle albums, Repeat all, Repeat one.
- **Shuffle albums is left off the scale while playing a single album**, where it would do nothing, unless it is already the current mode.
- **The engine already keeps shuffle and repeat** as two settings, saved in its settings file. Each mode sets both:

  | Mode | Engine shuffle | Engine repeat |
  |---|---|---|
  | Off | Off | Off |
  | Shuffle songs | Songs | All |
  | Shuffle albums | Albums | All |
  | Repeat all | Off | All |
  | Repeat one | Off | One |

  Any other pair already saved (from EchoPod, for example) shows as the nearest mode: shuffle wins over repeat.
- **Icons:** → for Off, crossed arrows for Shuffle songs, crossed arrows with a small square for Shuffle albums, a circular arrow for Repeat all, the same with a "1" for Repeat one. _Open_: final icons.
- **Start mark:** the current mode when you grabbed it. The scale stops at both ends rather than wrapping, so an overshoot is undone by turning back.
- **Live (Agreed 2026-12-04):** when the wheel rests on a mode for `SETTLE_MS`, it's set. Passing over Shuffle songs on the way to Repeat all doesn't reshuffle anything.
- Name line: SHUFFLE / REPEAT · {MODE}. Hint line: STOP TURNING TO SET IT while the mode under the pointer isn't set yet, then SET in `acc` once it is. No toast: the arc already shows it.
- OK sets a mode still waiting at once, and lets go.
- **The mode belongs to the whole player, not to one album** (Default).
- **What happens at the end of a song:**
  - Repeat one: the same song again.
  - Shuffle songs / Shuffle albums: the next song in the shuffled order, and it keeps going (the engine reshuffles when it wraps).
  - Repeat all: the next song, and after the last, the first.
  - Off: the next song, and after the last, stop and pause.
- **On a station** the stop is disabled (section 6), and stations ignore the mode: a station always plays its schedule.

---

## 5. OK and hold OK on this screen (Agreed)

| State | OK | Hold OK (450 ms) |
|---|---|---|
| Arc down | Play / pause | Home |
| Arc up, on Play/Pause | Play / pause | Home |
| Arc up, on another stop | Grab it, or toggle Favourite at once | Home |
| A control grabbed | Let go now: a waiting change happens at once; on another Queue song, play it (section 4) | Home: changes already made stay, a waiting one is dropped |

Hold OK always goes home, as on every other screen (SPEC 5.1).

**Favourite** toggles the song in the song favourites (hook E11, section 10), toasts "Added to favourites" or "Removed from favourites" (or "Favourites are full"), and the pointer springs back to Play/Pause. It marks the song, not the album.

---

## 6. On a radio station (Default)

- Shuffle/Repeat is disabled:
  - its icon is drawn at 35% opacity;
  - the name line says SHUFFLE / REPEAT;
  - the hint line says NOT ON A RADIO STATION;
  - OK toasts "A station plays in its own order".
- Queue looks ahead only (4.2).
- Favourite works as anywhere.
- Jumping in Position and playing a song from Queue both make the station TIME-SHIFTED, as pausing already does (SPEC 8.4).

---

## 7. Input summary

| Input | Arc down | Arc up, choosing | Grabbed |
|---|---|---|---|
| Turn | Raises the arc (moves nothing) | Moves one stop per click, looping | Changes the control; Position and Shuffle/Repeat act when the wheel rests for `SETTLE_MS`; Queue browses |
| Turn within 1.2 s of a vol tap | Volume (section 9) | Volume | Changes the control (the wheel stays with it) |
| OK | Play / pause | Act on the stop (section 5) | Let go now (Queue: play the song) |
| Hold OK | Home | Home | Home; changes already made stay |
| No turn for a while | — | After 2 s: arc sinks, pointer back to Play/Pause | After `GRAB_IDLE_MS`: lets go, arc sinks |
| Tap vol ± | One volume step; the arc rises showing the volume scale for 1.2 s | Same, then back to the stops | One volume step; the name line shows VOLUME · {n} for 1.2 s |
| Hold vol ± | Next / back (section 9); drops the arc | Same | Same |

---

## 8. Motion (Default)

All of these use SPEC 5.4's easing, and none at all with Reduce motion:

- the arc rising and sinking;
- the stops, the volume scale, the Position marker and its scale, and the Shuffle/Repeat icons sliding under the pointer;
- the covers sliding in the Queue and on a skip;
- the pointer springing back to Play/Pause.

Never block input on an animation.

---

## 9. Side buttons and volume, on every screen (Agreed)

**Volume runs 0–50**, the engine's real steps (Agreed). There is no 0–30 scale anywhere.

- **Tap:** the volume changes one step on the press, so taps feel instant.
- **Tap then turn (Agreed):** for `VOLUME_TURN_MS` (1200 ms) after a tap, the wheel changes the volume, one step per click and 3 steps per fast click. Each click or tap restarts the window.
  - This works on every screen, and with the screen off. It's safe in a pocket because the wheel only does it after a deliberate press.
  - On screen it's always visible: on Now Playing the volume scale is on the arc; elsewhere the volume pill (SPEC 6.3) is showing.
  - While a Now Playing control is grabbed, the wheel stays with that control; taps still change the volume.
- **Hold for 700 ms** (`SKIP_HOLD_MS`) skips. One hold, one skip; holding on doesn't skip again.
- **Hold feedback (Default), from 250 ms** (`SKIP_SHOW_MS`):
  - At 250 ms the press counts as a hold: **the volume goes back to where it was** (Agreed), so a skip only blips the volume for a quarter of a second.
  - A pill near the top, as a toast (`selBg`, 24 px tall, at y 30), says what the hold will do.
  - A 1.5 px line under the words (`selMute` track) fills in `acc` over the rest of the 700 ms.
  - On Now Playing, the cover also slides up to 25% of a step toward the song it will play, then completes the slide when the skip happens.
  - **Releasing between 250 and 700 ms cancels the hold:** no skip, and the volume stays where it was before the press (Default).
- **Hold vol + (next):**
  - The next song in play order: Up Next first, then the queue (shuffled when Shuffle is on).
  - With Repeat one, it still goes to the next song.
  - On the last song with Off or Repeat one, nothing happens and the pill says "That's the last song".
  - With Repeat all or either Shuffle, it wraps to the first song.
  - On a station, the next song, TIME-SHIFTED.
- **Hold vol − (back, Agreed: the standard way):**
  - More than 3 s into the song, it goes back to the start of the song.
  - Otherwise it goes to the previous song in play order.
  - On the first song, or on a station, it always restarts the song.
  - There's no "back to where you were" undo.
- **Radio screen (Agreed):** the same as everywhere: holding skips songs. Locked on a station, it skips the station's song (TIME-SHIFTED); between stations nothing is playing, so the pill says "Nothing is playing". There's no hold to jump stations.
- **On screens other than Now Playing**, a skip toasts "Next · {title}", "Previous · {title}" or "From the start".
- **Screen off:** the same timings, no visuals.
- **Volume display:** on Now Playing, the volume scale on the arc. Everywhere else, SPEC 6.3's pill, hidden while the hold pill shows.

### 9.1 Volume scale on the arc

- 51 positions, 3° apart, sliding under the pointer.
- Ticks are 9 px at every 5th step and 5 px otherwise: `ink` up to the current volume, `mute` above it, and a 12 px end tick past each end.
- Numbers every 10 steps in the small-capitals font, `mute`.
- Name line: VOLUME · {n}.

---

## 10. Engine and saved state

- **Queue order** reads the engine's Up Next (filled by `player_play_next` elsewhere) before the play queue. Playing a song from Queue uses `player_jump_to_queue` or `player_jump_to_up_next`.
- **Queue order** comes from the engine's play queue and Up Next, so it matches what will play, shuffle included. A station's look-ahead comes from its schedule (hook E8).
- **Shuffle/Repeat** use the engine's shuffle and repeat settings (`player_set_shuffle`, `player_set_repeat`), which the engine already saves. Nothing goes in `/.dial/settings.bin` for them.
- **Song favourites (Agreed): kept by NeoDial, no engine change (E11).**
  - The song key is the engine's existing `listen_stats_track_key`, a hash of artist, album and title that the listening history already uses, so it survives rescans.
  - NeoDial keeps the store (`src/neodial/song_favorites.c`) with the engine's generic favourites list (`library/favorites`, 256 songs), saved as `/.echo/song_favorites.bin` beside `favorites.bin`. The engine and the Echo Mini build are unchanged.
  - Album favourites stay as they are, for browsing.
- **Favorites station (Agreed):** plays every favourite song plus every song on a favourite album, each once (SPEC 8.2). Stations are built at start-up and after a rescan, so a song favourited now joins the station at the next rescan.
- **Playing a song from Queue on a station** moves the station's schedule to it, as a time-shift does.
- Nothing about the arc is saved. It always starts down, with the pointer on Play/Pause.

---

## 11. Strings

Use these as they are. Name and hint lines are in capitals.

- **Name line:**
  - PLAYING or PAUSED on Play/Pause, POSITION, QUEUE, SHUFFLE / REPEAT · {OFF | SHUFFLE SONGS | SHUFFLE ALBUMS | REPEAT ALL | REPEAT ONE}, SHUFFLE / REPEAT, FAVOURITE, FAVOURITE · ON, VOLUME · {n}
  - POSITION · {m:ss} · {+|−}{m:ss}
  - QUEUE · PLAYING NOW, NEXT {n} · {TITLE}, EARLIER {n} · {TITLE}
- **Hint line:** STOP TURNING TO JUMP, STOP TURNING TO SET IT, SET, TURN TO PICK A SONG, OK PLAYS IT, NOT ON A RADIO STATION
- **Hold pill:** Next song ›, ‹ Previous song, ‹ From the start, That's the last song, Nothing is playing
- **Toasts:** Added to favourites, Removed from favourites, Favourites are full, A station plays in its own order, Next · {title}, Previous · {title}, From the start
- **Times row:** PAUSED

---

## 12. Constants

| Constant | Value |
|---|---|
| `ARC_IDLE_MS`, arc sinks after | 2000 ms (_Measure_; 3000 if rushed) |
| Arc travel | 92 px |
| Arc circle | centre (120, 672), radius 400 |
| Stops | 5, spaced 9° (about 60 px) |
| Volume steps | 0–50, one per click or tap |
| Volume scale spacing | 3° per step |
| `VOLUME_TURN_MS`, wheel is volume after a tap | 1200 ms |
| Volume fast click | 3 steps |
| Position scale spacing | 3.2° per step |
| Shuffle/Repeat spacing | 12° |
| `SETTLE_MS`, Position and Shuffle/Repeat act after the wheel rests | 500 ms (_Measure_) |
| `GRAB_IDLE_MS`, Position or Shuffle/Repeat lets go | 3000 ms (_Measure_) |
| `QUEUE_IDLE_MS`, Queue lets go | 6000 ms (_Measure_) |
| `RELEASE_FADE_MS`, the scale fades before letting go | 1000 ms |
| Queue scale spacing | 9° |
| `SEEK_TICKS` | 24 steps per song (_Measure_: the wheel's clicks per turn) |
| `SEEK_MAX_S` | 30 s |
| Position fast click | 3 steps |
| Queue look-ahead on a station | 5 songs |
| `SKIP_HOLD_MS` | 700 ms |
| `SKIP_SHOW_MS`, hold pill shows and volume goes back | 250 ms |
| Back restarts the song after | 3 s (the engine's `PLAYER_RESTART_THRESHOLD_MS`) |
| Volume shown after a tap | 1200 ms |
| Cover | 174 px, scaled from 112 px while drawing |
| Cover slide | 150 px per step, neighbours at 60% |
| Hold-to-skip cover nudge | up to 25% of a step |
| OK hold | 450 ms (unchanged) |

---

## 13. Tests

Unit tests for the input logic, independent of drawing:

1. Arc down: one click raises the arc and leaves the pointer on Play/Pause; OK pauses.
2. From Play/Pause: left is Favourite, right is Position; five clicks either way come back to Play/Pause.
3. Position grabbed: four clicks on a 9:22 song move the marker about 94 s; the music keeps playing until the wheel rests for `SETTLE_MS`, then jumps there; turning back to the start mark and resting jumps back; turning out and back before resting doesn't jump; OK jumps at once; hold OK goes home dropping a waiting jump; a song change lets go.
4. Queue grabbed: the next songs are Up Next first, then the shuffled order when Shuffle is on. Turning plays nothing; OK on +2 plays that song from 0:00 and lets go; OK on the current song lets go; `QUEUE_IDLE_MS` without a turn lets go with nothing played.
5. Queue in an album shows track numbers and keeps the big cover still.
6. Shuffle/Repeat: resting on a mode for `SETTLE_MS` sets it, passing over one doesn't; each mode sets the engine's shuffle and repeat pair; each mode's end-of-song rule (4.3); Shuffle albums is missing from the scale in a single album unless current; disabled on a station; stations ignore the mode.
7. Favourite toggles the song (not the album) and springs back; the Favorites station includes favourite songs and favourite albums' songs, once each.
8. Idle: 2 s without a turn sinks the arc; `GRAB_IDLE_MS` without a turn lets a grabbed control go and sinks the arc, keeping what it changed; the screen timeout drops a grab the same way.
9. Hold OK: goes home from every state; changes already made stay, a waiting one is dropped.
10. Side buttons: a press changes the volume one step at once; turns within 1.2 s change the volume and restart the window; at 250 ms of holding the volume goes back; a 700 ms hold skips once; a release at 500 ms neither skips nor changes the volume; back restarts after 3 s and goes to the previous song before; the last song with Off refuses; Repeat all wraps; on the Radio screen a hold skips the station's song.
11. Screen off: the same side-button results; the wheel does nothing except within 1.2 s of a vol tap.

---

## 14. Open questions

1. **Final icons** for the five stops and five modes.
2. **Cover:** does the smooth 112 → 174 scaling look good enough on the device? If not, a rescan that stores larger covers (flash space and rescan time).
3. **Arc idle time:** is 2 s right on the device?
4. **Seek step:** set `SEEK_TICKS` to the wheel's measured clicks per turn so "one turn = one song" holds.
5. ~~Song key~~: closed. It's `listen_stats_track_key` (section 10).
6. **Small-capitals font:** where it goes, given the faces window is full (section 2.2).
7. **Skip slide:** the cover nudge while holding vol ± and the cover slide on a skip (section 9) aren't built yet.
8. **Play next:** it left this screen (section 4.2). Should the library lists offer it instead?
9. **Settle and grab idle:** are 500 ms, 3 s and 6 s (Queue) right on the device? (section 12). No published guideline gives these numbers: Apple's crown API has an "idle" event but no duration, so they are a starting point to tune by feel.
