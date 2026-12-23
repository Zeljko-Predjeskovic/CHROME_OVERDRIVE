CHROME//OVERDRIVE  -  v0.3 Alpha
================================

A cyberpunk isometric action-roguelike for the PSP: katana and mono hammer, pistol and shotgun,
quickhacks, Overdrive, parries and finishers, through a run of connected rooms in the Undercity.

THIS IS AN EARLY ALPHA. Things are missing and things will break. Feedback is welcome.

REQUIREMENTS
- PSP-2000, PSP-3000 or PSP Go with custom firmware (for example ARK-4) to run homebrew.
- PSP-1000 is NOT supported (the game needs the 64 MB memory mode).
- Tested on: PSP-3000 with ARK custom firmware.

INSTALL
1. Copy the folder PSP/GAME/CHROME/ from this archive to the Memory Stick, so that you have
   ms0:/PSP/GAME/CHROME/EBOOT.PBP and ms0:/PSP/GAME/CHROME/chrome.pak
   (PSP Go internal storage: ef0:/PSP/GAME/CHROME/).
2. Start CHROME//OVERDRIVE from Game > Memory Stick.
chrome.pak holds all the art; without it the game runs in plain grey shapes.

CONTROLS
  Square         light attack (combo)          Triangle   heavy attack (hold to charge)
  Cross          dash                          Circle     shoot
  L              guard, tap in time to parry   R          lock-on
  L + R          Overdrive                     Down       switch melee weapon
  Up (tap)       quickhack the locked target   Up (hold)  choose the hack, left/right
  Left           cyberware                     Square on a staggered enemy: finisher
  Start          pause (shows the controls)
  Title screen   Up/Down: RUN or INFILTRATION
  Infiltration   Up near a terminal/hostage/server: interact; Square from behind: takedown;
                 Select: facility map; lock a camera (R) and hack it (Up)

FILES THE GAME WRITES (next to the EBOOT)
  meta.sav  your permanent unlocks         log.txt  a session log - attach it to bug reports

LICENSE
  Code: MIT. Art, sound, name and logo: CC BY-NC 4.0. See LICENSE and LICENSE-ASSETS.

CHANGES
  v0.3 Alpha (build 21): the hideout hub with permanent upgrades bought with DATA (kept on
  death, saved with backup); boss JACKAL KING in 3 phases at the end of a run; vendors: clinic,
  weapons dealer, black market; synthesized music (8 tracks) and reworked sound effects;
  drone swarm at full drone size.
  v0.2 Alpha (build 20): new mode INFILTRATION (stealth: mazes, guards with vision cones,
  hackable cameras, codes / hostage / data objectives, 3 floors, GHOST/SILENT/LOUD rating).
  Hold Circle to fire automatically. Drones: bigger hitbox, slower, fewer; new drone swarm.
  v0.1 Alpha (build 19): first public build. Run mode with 4-6 rooms, shop, level-ups,
  cyberware, 5 enemy types, pixel-art sprites, new HUD, title screen.
