# NeoDial user guide

NeoDial is replacement firmware for the Fosi DAP Neo, built around its wheel. An orange pointer stays still and the content moves under it, one step per click. **Turning only looks; pressing OK acts.**

NeoDial is unofficial. It isn't made, endorsed or supported by Fosi Audio.

## Before you install

- **Know the way back.** The surest way back to the stock firmware is a backup of your own player, made in recovery mode before you install. See [Going back to the stock firmware](going-back-to-stock.md). If you skip the backup, each release also carries Fosi Audio's official stock firmware, for emergencies only; its tool needs a Windows computer.
- **Music goes on the microSD card**, FAT32 or exFAT, in any folder layout. NeoDial keeps its library, covers and settings in a hidden `.echo` folder on the card, so leave some free space. If the card is full, it says so and saves nothing.
- Charge the player before installing.

## Installing

1. Download the latest `DP3_Vnnn.IMG` from the releases page.
2. Connect the Neo to your computer with a data USB cable, and copy the file to the top level of its internal storage, not the microSD card. On a Mac, also delete the `._DP3_Vnnn.IMG` file macOS leaves next to it, if you can see it.
3. Eject, unplug, and switch the Neo off and on. The stock firmware installs the file, deletes it and starts NeoDial.

On the first start, NeoDial scans the card, finds the album covers and builds the radio stations. That takes a while on a big library; later starts are quick.

## Updating

1. While NeoDial runs, connect the Neo to your computer, pick Storage, and copy the new `DP3_Vnnn.IMG` to the top level of the internal storage.
2. Eject both drives and unplug. NeoDial installs the update with a percentage, then switches off.
3. Switch it on.

NeoDial installs the highest-numbered `DP3_Vnnn.IMG` it finds. Once it's installed, NeoDial deletes that file and any older `DP3_V` images, so a leftover can't put an older version back. It never installs a stock Fosi image. If an install fails or the file isn't a NeoDial image, it says so and leaves the file where it is.

## Controls

| Control | Screen on | Screen off |
|---|---|---|
| Turn the wheel | Move one step per click | Nothing |
| OK, press | Act on what's under the pointer | Play / pause |
| OK, hold | Go home, from any screen | Nothing |
| Vol + / Vol −, press | Volume one step up or down | The same |
| Vol + / Vol −, press then turn | For a moment after a press, the wheel changes the volume | The same |
| Vol +, hold | Next song | The same |
| Vol −, hold | Back to the start of the song, or the previous song in its first 3 seconds | The same |
| Power, press | Screen off | Screen on, at Home |
| Power, hold 2 s | Switch off | Switch off |

Spinning the wheel fast moves further: two albums at a time on the Shelf, a letter at a time in the Library's A–Z lists.

Every menu and list loops round: turning on past the last item comes back to the first, and turning back from the first goes to the last. A fast spin stops on the last item first, so you see the end before it wraps.

Music keeps playing with the screen off, and the wheel does nothing then, so it's safe in a pocket.

## Home

Home is a dial of sources. Turning moves the scale: one click nudges it, a second click in the same direction moves to the next source. The dial loops, so turning on past Settings comes back to Library. The top half shows what's on the source under the pointer. OK opens it.

The sources are Library, Shelf, Playing (while something is loaded), Radio, Books and Podcasts (when the card has some), and Settings.

The bar along the top of every screen shows the battery, with its percentage beside it, and a play or pause mark while a song is loaded. Home shows the time on the left.

## Shelf

Every album, A–Z, as a rack of CD jewel cases. The album facing you is the selected one, with its title, artist and year under it; the albums either side show their spines. Turning slides the rack one album per click; spinning fast shows the first letter on the cover. OK opens the case: the lid swings open beside the disc, then the album's songs appear. OK on a song plays the album from there. The list starts with "‹ Back" just above the first song: turn up to it and press OK to go back to the Shelf, on the same album.

## Library

Plain lists of everything: Songs, Artists, Album artists, Albums, Genres, Playlists (`.m3u` and `.m3u8` files) and Folders (the card's own folders). Every list below the menu starts with "‹ Back". OK on a song plays that list from there.

## Now Playing

The cover, the song, the artist and album, and the time. Turning raises a dial of controls along the bottom:

- **Play/Pause**, where it rests.
- **Position**: OK grabs it, turning moves the marker while the music plays, and OK jumps there.
- **Queue**: the songs coming up. Pick one to play it now or next.
- **Shuffle/Repeat**: Off, Shuffle songs, Shuffle albums, Repeat all, Repeat one.
- **Favourite**: marks the song. Favourites become a radio station after a rescan.

The dial sinks again after 2 seconds without a turn. OK on Play/Pause pauses or plays.

## Radio

Your library as radio stations: Everything, each playlist, Favorites, your biggest genres and decades, Forgotten (albums you haven't played in six months), Unplayed and Late night (what you play after 22:00). Each appears once there's enough music for it; the ones that need listening history come with time. Turn the wheel to tune; between stations you hear static. Each station plays on a schedule, so tuning in joins a song partway through, like real radio. OK on a station opens Now Playing with it.

Settings → Radio stations shows, hides, moves and adds stations (by genre, decade or artist).

## Books and Podcasts

Put audiobooks in a top-level folder called `Audiobooks` and podcasts in one called `Podcasts`. They then get their own sources on Home, and they remember where you stopped.

## Bluetooth

Settings → Bluetooth → On, then Pair new device, and pick your headphones from the list. NeoDial reconnects to remembered headphones; a remembered device can also be connected, disconnected or forgotten from its own page. Headphone buttons for play, pause, next and previous work.

## Connecting to a computer or phone

When you plug the Neo into a computer or phone, it asks what to be:

- **Storage**: the microSD card and the internal storage show up as drives, for copying music or an update.
- **DAC**: a USB sound card, playing through the Neo's headphone output (see below).
- **Charge only**: it just charges and keeps playing.

Turn to one and press OK. Holding OK, or waiting 5 seconds, picks the one marked in orange: Settings → USB mode (Storage or DAC). Turn Settings → Ask when connected off to always use USB mode without asking. A charger that isn't a computer doesn't ask.

## Using the Neo as a USB DAC

1. Plug in the USB cable and pick DAC. The Neo shows "USB DAC". No driver is needed on Windows 10 and later, macOS, Linux or Android.
2. On the computer, choose **NeoDial** as the sound output.
3. Start low. The DAC has its own volume, separate from music, starting at 30 of 50 and remembered for next time. The computer's volume works too.

| Control | In DAC mode |
|---|---|
| Turn the wheel | Volume |
| Vol + / Vol −, press | Volume one step |
| Vol +, hold / Vol −, hold | Next / previous song on the computer |
| OK, press | Play / pause on the computer |
| OK, hold | Leave DAC mode (or unplug) |
| Power, press | Screen off and on |

It plays 16 or 24-bit at 44.1 or 48 kHz; set the computer to 48 kHz if it offers higher rates. The equalizer doesn't apply. The screen goes off by itself after the Screen timeout.

## Settings

| Setting | What it does |
|---|---|
| Radio stations | Show, hide, move and add stations |
| Equalizer | Presets: Off, Retro, Bass, Heavy, Pop, Jazz, Unique. Also through Bluetooth; not in USB DAC mode |
| Sleep timer | Off, 15, 30 or 60 minutes, then pause |
| Bluetooth | Headphones |
| Battery | Charge level |
| Battery % | On: the percentage shows beside the battery at the top of every screen |
| Screen timeout | How long before the screen goes off; it dims 5 seconds before |
| Auto off | Switches off after a while with nothing playing (never while playing or charging) |
| USB mode | Storage or DAC: what plugging into a computer does, or the choice marked when it asks |
| Ask when connected | On: choose Storage, DAC or Charge only each time you plug in. Off: always use USB mode |
| Brightness | Screen brightness |
| Time and date | Opens the hour, minute, day, month and year. Press OK on one, turn to change it, press OK to set it. Syncing from a computer also sets the time |
| Clock | 24-hour or 12-hour time |
| Reduce motion | No sliding or easing |
| Palette | Auto, Paper (light) or Ink (dark) |
| Rescan music | Scans the card again after you change the music |
| About | The version |

## Supported files

FLAC, ALAC, MP3, AAC, Opus, Ogg Vorbis, QOA and WAV. Covers come from art embedded in the files, or a `cover`, `folder`, `front` or `albumart` JPEG or PNG next to the songs.

## Not there yet


- Balance.
- Hiding or reordering Home's sources.

## If something goes wrong

| What you see | What to do |
|---|---|
| "Update not installed" | The file isn't a NeoDial image for the Neo. Download it again and copy it again. |
| The player doesn't start | Recovery mode: [Going back to the stock firmware](going-back-to-stock.md), which also covers writing NeoDial directly. |
| Something else | Open an issue with a photo of the screen and what you did just before. |
