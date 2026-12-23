# CHROME//OVERDRIVE

A cyberpunk action roguelike for the **PlayStation Portable**.

Fight through the Undercity with a katana or a mono hammer, a pistol or a shotgun. Parry attacks at
the last moment, break your enemies' guard and finish them, hack their weapons and cameras, and
trigger **Overdrive** to slow the world down. Every run is a new map of rooms with shops, vendors and
an elite, and at the end waits the gang leader **JACKAL KING**. Between runs you return to your
hideout and spend what you earned on permanent upgrades.

Or play **Infiltration**: sneak through a facility maze, stay out of the guards' sight, loop the
security cameras, find the codes, free the hostage or steal the data - and get out without a trace.

> **Early alpha.** Things are missing and things will break. Feedback is welcome.

| | |
|---|---|
| ![Title](docs/screenshots/title.png) | ![Fight](docs/screenshots/fight.png) |
| ![Boss](docs/screenshots/boss.png) | ![Infiltration](docs/screenshots/infiltration.png) |
| ![Hideout](docs/screenshots/hideout.png) | ![Clinic](docs/screenshots/clinic.png) |

## Download

Get the newest `CHROME_OVERDRIVE_v…zip` from the **[Releases page](https://github.com/Zeljko-Predjeskovic/CHROME_OVERDRIVE/releases)**
(the ZIP under *Assets*, not the "Source code" files). It contains the ready game folder
`PSP/GAME/CHROME/` with `EBOOT.PBP` and `chrome.pak`.

## Play on a real PSP

You need a **PSP-2000, PSP-3000 or PSP Go with custom firmware** (for example ARK-4) to run
homebrew. The PSP-1000 is not supported (the game needs its 64 MB memory mode).

1. Connect the PSP by USB (*Settings → USB Connection*) or put the Memory Stick in a card reader.
2. Unzip the download and copy the folder `PSP/GAME/CHROME/` onto the Memory Stick, so that you have
   `PSP/GAME/CHROME/EBOOT.PBP` and `PSP/GAME/CHROME/chrome.pak`
   (PSP Go internal storage: the same path on `ef0:`).
3. Eject safely, then start **CHROME//OVERDRIVE** from *Game → Memory Stick*.

## Play on PPSSPP (PC, Mac, Android, iOS)

1. Install [PPSSPP](https://www.ppsspp.org/).
2. Unzip the download.
3. In PPSSPP choose **Load…** (or open the *Games* tab and browse) and open
   `PSP/GAME/CHROME/EBOOT.PBP`. Keep `chrome.pak` in the same folder, or the game is drawn in plain
   grey shapes.
   *Alternative:* copy the `CHROME` folder into PPSSPP's memory stick folder
   (`memstick/PSP/GAME/`, see *Settings → System → Memory Stick folder*); then the game shows up in
   the *Games* tab.

## Controls

| Button | Action |
|---|---|
| Left stick | move (tilt gently to sneak) |
| □ | light attack · on a staggered enemy: finisher · from behind in Infiltration: silent takedown |
| △ | heavy attack (hold to charge) |
| × | dash |
| ○ | shoot (hold for automatic fire) |
| L | guard · tap just before a hit to parry |
| R | lock on |
| L + R | Overdrive |
| ↑ | quickhack the locked target (hold ↑ and use ←/→ to choose) · interact (terminals, hostage, vendors' stations, hideout) |
| ↓ | switch melee weapon |
| ← | cyberware |
| Start | pause (shows the controls; △ twice returns to the hideout) |
| Select | Infiltration: facility map |

The game saves your permanent progress (`meta.sav`) and writes a log (`log.txt`) next to the
EBOOT. If something goes wrong, attaching `log.txt` to a bug report helps a lot.

## Building from source

See **[docs/BUILDING.md](docs/BUILDING.md)** for building, tests, the PPSSPP picture test, CI and
the notes of every build. Design documents are in [docs/](docs/).
Maps, art and enemy data can be edited in the local WORKSHOP editor: `make editor` (see [docs/BUILDING.md](docs/BUILDING.md#editor-workshop)).

## License

Code: [MIT](LICENSE). Art, sound, name and logo: [CC BY-NC 4.0](LICENSE-ASSETS).
