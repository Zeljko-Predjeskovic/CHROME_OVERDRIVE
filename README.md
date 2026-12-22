# CHROME//OVERDRIVE

Isometric 2.5D cyberpunk action roguelike for the PSP (PSP-3000, ARK CFW), written in C11 with pspdev.

- Design: [docs/GDD.md](docs/GDD.md) · Combat rules: [docs/COMBAT_SPEC.md](docs/COMBAT_SPEC.md)
- Plan: [docs/ROADMAP.md](docs/ROADMAP.md) · Combat plan: [docs/COMBAT_PLAN.md](docs/COMBAT_PLAN.md)
- Tests: [docs/TEST_LOG.md](docs/TEST_LOG.md)

## Build

```bash
export PATH="$PATH:$HOME/pspdev/bin"
make            # EBOOT.PBP for the PSP
make test       # unit tests on the Mac/PC, no PSP SDK needed
```

Copy `EBOOT.PBP` to `ms0:/PSP/GAME/CHROME/EBOOT.PBP`.

## Layout

| Folder | What |
|---|---|
| `src/combat/` | combat rules and enemy AI, pure C (no PSP calls), unit-tested: actors, moves, parry, dash, poise, overdrive, lock-on, bodies |
| `src/game/` | arena rules (waves, restart, feedback) and the test bot (pure C, unit-tested); `draw.c` draws them |
| `src/input.c` | PSP buttons to combat intents (L+R chord, lock-on), unit-tested |
| `src/gfx.c` | sceGu: isometric 3D pass with depth buffer, 2D HUD pass, bitmap font |
| `src/core/` | RAM log, arenas, memory budget, sleep save (from the ECHO project) |
| `src/main.c` | PSP entry point: memory check, combat benchmark, then the arena loop |
| `src/autotest.c` | test build only: scripted play in PPSSPP with frame dumps |
| `tests/` | unit tests, one file per module |

## Build 2: the graybox arena

Waves of Street Punks in an isometric arena. Controls: □ light, △ heavy (hold to charge), × dash,
L guard/parry, R lock-on, L+R Overdrive, □ on a staggered enemy = finisher, Start = pause.

`log.txt` next to the EBOOT gets the memory check, the combat benchmark and, every 600 frames, the
cost of update and draw and the GE wait. These numbers only mean something from the PSP.

## Build 3: debug tools

Select opens the debug menu and freezes the fight. D-pad up/down picks a line, left/right changes it,
R steps one frame, × on the last line restores the spec values, Select closes.

- HITBOXES: body circles (yellow while invulnerable), attack reach (white outline in startup, red
  while active), the lock line.
- FRAME INFO: above each fighter the action, frame / length and phase (S startup, A active,
  R recovery; a guard shows PP, P or B for perfect parry, parry or block), then HP, poise and time
  factor.
- SPEED: 1/1, 1/2, 1/4, 1/8. Presses during skipped frames count for the next step.
- Live values: parry and dash windows, hitstop %, walk speed, Overdrive drain, punk reaction time,
  melee tokens. They last until you reset them or quit, and a restart keeps them.

The bottom line shows the real frame rate from the display's vblank counter. `log.txt` adds the
frame rate, missed vblanks and the longest frame every 600 frames, and at boot the time of a fixed
loop: about 90900 us on the PSP-3000 while the firmware reports 333 MHz.

## Build 4: placeholder sound

A synthesizer in code (as in ECHO; samples later) plays the sound column of COMBAT_SPEC 12: light and
heavy hits, block, parry and perfect parry, dodges, stagger, finisher, Overdrive on and off, player
hurt, death, the tone of an unparryable attack (section 9) and wave clear. While the player's
Overdrive runs, every effect plays an octave lower. `log.txt` counts effects played and dropped.

Listen on the Mac without a PSP: `make sounds` writes every effect to `build/sfx/*.wav`.

## Build 5: playtest numbers

For the Phase 1a playtest (`docs/PLAYTEST_1A.md`). The game counts, per tester and minute, the enemy
attacks that reached the player and how many were parried, blocked, dodged or hit, plus kills,
deaths, first parry, finishers and Overdrives. `log.txt` gets a line per minute and a summary per
tester. Select in the pause screen ends a tester (the log is saved at once) and starts the next one
with a fresh run. Using the debug menu or slow motion marks the tester `DEBUG USED`.

## Build 6: pistol (Phase 1b)

○ shoots (COMBAT_SPEC 4.4): 12 rounds, reload 45 frames when empty or after 90 frames without a
shot, aim at the lock target or up to 15° of aim help. Shooting cancels the recovery of a melee
attack and keeps the light chain open (light → shot → light is light 2). Guard parries or blocks
bullets from the front, a dash flies through them, and in Overdrive they crawl in world time with
a long tracer. The HUD shows the rounds or the reload. Enemies can carry the same gun; Street Punks
don't (the Gunslinger comes next).

## Build 7: Gunslinger (Phase 1b)

From wave 2 on, Chrome Jackals Gunslingers join the punks (one in wave 2, two from wave 3). They
are redder, slimmer and wear a hat. A Gunslinger keeps 120-180 E away, runs from melee and dashes
to the side when you get close. Before a burst its red laser line follows you for 20 frames, then
freezes and blinks for 10: step or dash aside then and all three bullets miss. Bullets can be
parried or blocked from the front. At most two Gunslingers shoot at the same time.

## Build 8: guard drone (Phase 1b)

From wave 4 a Machine Division guard drone joins (two from wave 5). It hovers above blade height,
so slashes pass under it, but bullets hit it. Every 90 frames it aims with a red laser and fires a
single shot, then sinks for 45 frames: that is the window for the katana. It has no poise. Parry
two of its bullets (two pips under its health bar) and it staggers, drops and can be finished.

## Build 10: overdrive energy complete (Phase 1b)

All energy rules of COMBAT_SPEC 8.2 now have their own tests (`tests/test_overdrive.c`): +20/+10
parry, +15 perfect dodge, +10 kill, +25 finisher, +2 per second, capped at 100, no gain while active,
40 per second drain, 6 invulnerable activation frames, a stagger ends it, 60 frames cooldown. Fixed:
drain and passive gain lost up to a third to rounding (now exact over any time). Afterimages now
appear every 4th frame in overdrive (8.3), a dash still leaves one every 2nd. The 6 activation
frames show a cyan/pink glitch on the player.

## Build 9: Razor, the elite (Phase 1b)

Razor (black chrome, red shoulder plates, katana) fights with exactly the player's katana, guard and
overdrive. He attacks with 2-3 hit light chains or a heavy. Land two hits in a row and his blade
glows: now he may parry your light attacks (30 %). Switch to heavy, dash or wait for the glow to
fade. At most every 20 s (first after 10 s) a cyan glitch warns for 30 frames, then he goes into
overdrive for 90 frames while you run at half speed. He appears in waves 6, 9, 12 ...

Debug menu (Select): the new SPAWN ENEMY item picks Punk, Gunslinger, Drone or Razor with
left/right; X puts it 100 E in front of you. No need to play through the waves to test an enemy.

## Run mode (Phase 2)

Build 14 (`B14-run`) turns the arena into a run through 4-6 connected rooms (spec and proposals R21-R40 in
`docs/RUN_SPEC.md`).

- `src/run/runmap.c`: a seed gives a layered graph (start, combat rooms, one shop, one elite room with Razor,
  exit), 2-3 routes to the exit, rectangular rooms with pillars, doors and an enemy budget that rises with depth.
- `src/game/run_flow.c`: doors open when a room's last wave is cleared; walk into an open door to fade to the
  next room (HP, RAM, Overdrive and ammo carry over); cleared rooms stay cleared; clearing the exit wins.
  Death shows FLATLINED, then a new run with a new seed starts in the start room.
- `src/run/meta.c` + `src/core/meta_file.c`: meta progression in `meta.sav` next to the EBOOT (32 bytes, version
  and checksum; missing or corrupt = fresh). 40 total kills unlock "OVERCLOCKED START": runs begin with 50 Overdrive.
- `src/game/draw_run.c`: room walls, red (locked) / cyan (open) doors, minimap top right, room label, run screens.

Controls: as in the arena. Walk into a cyan door to change rooms. X skips the death screen (after 1 s) and starts
a new run from the results screen. The PSP boots into run mode; Select -> MODE switches between RUN and WAVES
(the endless waves of 1a). The shop room only shows a placeholder merchant; the shop module hooks into
`run_on_enter_shop()`.

## Test in PPSSPP

```bash
make clean && make AUTOTEST=1
scripts/ppsspp_autotest.sh
```

Plays a script (walk, lock-on, parry, Overdrive, finisher, waves, pause, death, restart), writes
yes/no checks to `shots/autotest.log` and frames to `shots/*.bmp`. Build the normal EBOOT again
(`make clean && make`) before copying to the PSP.
