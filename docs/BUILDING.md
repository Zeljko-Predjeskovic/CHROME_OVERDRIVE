# CHROME//OVERDRIVE – Building and development notes

Everything about building, testing and the history of each build. For playing the game see the [README](../README.md).

Isometric 2.5D cyberpunk action roguelike for the PSP (PSP-3000, ARK CFW), written in C11 with pspdev.

- Design: [docs/GDD.md](GDD.md) · Combat rules: [docs/COMBAT_SPEC.md](COMBAT_SPEC.md)
- Assets for Phase 3 (sizes, palette, ChatGPT prompts): [docs/ASSETS.md](ASSETS.md)
- Plan: [docs/ROADMAP.md](ROADMAP.md) · Combat plan: [docs/COMBAT_PLAN.md](COMBAT_PLAN.md)
- Tests: [docs/TEST_LOG.md](TEST_LOG.md)

## Build

Needs [pspdev](https://pspdev.github.io/) for the PSP build, Python 3 with numpy for the art archive.

```bash
export PATH="$PATH:$HOME/pspdev/bin"
make assets          # assets/build/chrome.pak and the XMB images (Python)
make                 # EBOOT.PBP for the PSP (dev build: debug menu on Select, timing line)
make RELEASE=1       # release build: no debug menu, no timing line
make test            # unit tests on the Mac/PC, no PSP SDK needed
make test-tools      # Python tests of the art tools and the editor server
make test-editor     # JS tests of the editor (node --test, Node 20+)
make editor          # the WORKSHOP content editor on http://127.0.0.1:8765/
make data            # data/*.json -> src/gen/*.c (validates first)
scripts/make_release.sh 0.3-alpha   # release ZIP in release/
```

`make` copies everything to `dist/PSP/GAME/CHROME/` (EBOOT.PBP and chrome.pak): copy that folder to
`ms0:/PSP/GAME/CHROME/`.

## Continuous integration and releases

`.github/workflows/ci.yml` runs on every push: unit tests (Linux gcc), the Python tool tests, the
art archive, and the PSP dev and release builds. Each run uploads two artifacts,
`CHROME_OVERDRIVE-release-<n>` and `CHROME_OVERDRIVE-dev-<n>` (the ready-to-copy `PSP/GAME/CHROME`
folder with README and licenses). Pushing a tag `v*` (for example `git tag -a v0.4-alpha -m ... &&
git push origin v0.4-alpha`) also publishes a GitHub Release with the release package as
`CHROME_OVERDRIVE_<tag>.zip`; alpha and beta tags are marked as pre-release.

## Editor (WORKSHOP)

A local web app to draw maps, check and paint the art and edit enemy data, so content can be built
by hand ([docs/EDITOR_SPEC.md](EDITOR_SPEC.md)). It needs only Python 3 with numpy and a browser.

```bash
make editor                                  # = python3 -m tools.editor, opens the browser
python3 -m tools.editor --no-browser --port 8800   # other port, no browser
```

It listens on `127.0.0.1` only and refuses requests from other web pages (Host and Origin are
checked). It writes only below `data/` and `assets/hand/`; the BUILD tab runs `make data` and
`make assets`, which write `src/gen/` and `assets/build/`. Keys 1–6 switch tabs (Alt+1–6 inside
ASSETS and PIXEL, which use the digits themselves).

| Tab | What it does |
|---|---|
| 1 MAPS · RUN ROOMS | draws run room templates (`data/maps/rooms/*.json`): size, pillars, doors, props, spawns; the run generator picks them by room type and tier |
| 2 MAPS · INFILTRATION | draws infiltration floors (`data/maps/infil/*.json`) on the 48 × 40 grid: walls, doors, exit, guards with routes, cameras, objectives |
| 3 ASSETS | every packable image grouped like `assets/fix/`, with zoom, animation, overlays (cells, feet, gun anchors, tiling) and the checks (size, colours, seams, anchors) |
| 4 PIXEL | the pixel editor; saves to `assets/hand/<group>/<name>.png`, which wins over `fix/` and `src/` when packing (a reverted file goes to `assets/hand/.trash/`) |
| 5 ENEMIES | a form for `data/enemies.json` built from `data/enemies.schema.json`: limits, descriptions, changes against the saved file, validation |
| 6 BUILD | runs `make data` (validation report + generated C) and `make assets` (chrome.pak) and shows the log; then `make` and copy `dist/PSP/GAME/CHROME/` |

Every map is validated by `tools/mapgen` (also on save); `make data` refuses to write anything while
one has an error, and `python3 -m tools.mapgen --check` (run by CI) fails when `src/gen/` is out of
date. Commit `data/`, `src/gen/` and `assets/hand/` together.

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

## B13-progress: run progression module (Phase 2)

`src/progress/` is a pure C module (no PSP calls; wired into the game in B15) for everything a run
collects: XP per kill (Punk 10, Gunslinger 14, Drone 12, Razor 60, +5 for a finisher kill, +2 per
perfect parry), level curve `40 + 20 * (L - 1)` up to level 20, and on each level-up an offer of 3
different upgrades from a pool of 12 (rarity weights 6/3/1, maxed ones never offered). Kills always
drop credits, sometimes RAM/HP pickups, rarely a new weapon or implant. A merchant sells a medkit, a
RAM chip, an implant and a weapon or upgrade chip; rerolls cost 20, +15 each. Cyberware has 3 slots
(Optik, Koerper, Nervensystem), capacity 12 and 6 implants. `progress_mods()` folds upgrades and
implants into one `PlayerMods` struct (fixed point, 256 = x1.0) for the player's Actor, and
`progress_serialize()` stores the run in 64 bytes. Rules and proposals R1-R20:
`docs/PROGRESSION_SPEC.md`. Controls: see B15-integrate below.
## Build 11: quickhacks and HUD (Phase 1b/2)

All three quickhacks of COMBAT_SPEC 6 are in the shared combat core (`src/combat/hack.c`): the
player and enemies hack with the same Actor fields and rules. A hack goes to the lock-on target,
costs RAM up front (10 max, +1 per 120 frames, finisher +2) and uploads in the hacker's own time
while you keep moving and fighting. Taking poise damage, or the target being more than 300 E away
for 30 frames, aborts it and returns half the RAM (rounded up).

| Hack | RAM | Upload | Effect |
|---|---|---|---|
| Block weapon | 3 | 30 | target cannot shoot for 240 frames (drone: gun off) |
| Short circuit | 4 | 45 | 20 damage, 40 poise; double vs. machines, staggers the drone |
| Overdrive break | 5 | 15 | ends its overdrive, halves energy, frozen 30; overdrive blocked 300 |

Controls: tap **up** to upload the chosen hack (it goes out when you let go). Hold **up** 12 frames
to open the choice, **left/right** pick 1-3, let go to upload the pick; it stays chosen. No lock:
"NO TARGET".

Gunslingers now hack you ("Jam Optics", 4 RAM, 60-frame upload): a violet ring over you and a
warning tone. Hit the hacker or overdrive-break it to stop it; otherwise lock-on and aim help are
off for 180 frames ("OPTICS JAMMED"). One enemy hack at a time, at most every 10 s per Gunslinger.

HUD: HP, RAM pips (cost of the chosen hack outlined), overdrive, dash charges and the chosen hack
top left; bottom left two melee slots (katana, empty second slot) and the pistol with its rounds;
upload ring over the target; small icons over enemies whose gun or overdrive is blocked.
## Build 12: weapons and status effects (Phase 2)

Down on the D-pad switches between two melee weapons (COMBAT_SPEC 4.6): the other weapon is in hand
at once, the switch costs 8 frames, and it works from idle or any recovery (melee, shot, dash),
never from startup or active frames. Circle stays the gun.

- **Mono hammer** (2nd melee): slow two-hit chain, super armor on both heavies (also while
  charging). Hold triangle for 3 charge levels (20/40/60 frames, "LV n" over the player): damage
  30/40/50/60, and level 3 slams all around (64 E, 360°).
- **Shotgun** (2nd gun): 6 pellets over 30°, 4 shells, range 110 E. Point blank all 6 hit and
  stagger a Street Punk; at 55 E four hit, at 100 E two.
- **Status effects as data** (`src/combat/status.h/.c`): BURN, SLOW, WEAPON_BLOCKED, OPTICS_JAMMED,
  STUN, each a table row (duration in own frames, stacking rule, modifiers, DoT). Apply with
  `combat_apply_status(c, actor, id, src)`.
- **Stat modifiers** (`ActorMods` in `combat.h`, set with `combat_set_mods`): damage, poise damage,
  move, max HP, RAM, overdrive gain, crit. All zero = the old rules exactly.
- **Weapon registry** (`src/combat/weapons.h`): `weapon_get(id)`, names, `weapon_equip(actor, id,
  slot)`; core calls `combat_equip_melee` / `combat_equip_gun`.

The player starts with katana + pistol. Debug menu (Select): 2ND MELEE and GUN change the loadout
(kept for the next run), STATUS ON LOCK + X puts a status on the lock target (or on you). The HUD
shows the melee weapons, the gun and running statuses. Proposals V34–V45 in COMBAT_SPEC 21.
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
(the endless waves of 1a). The shop room has the merchant (B15, below).

## B15-integrate: progression in the run (Phase 2)

The progression module now runs inside run mode (`src/game/progress_flow.c`, drawn by
`src/game/ui_progress.c`; proposals R41-R55 in `docs/PROGRESSION_SPEC.md` 11). Every run starts at
level 1 with 0 credits and a fresh state from the run seed; death or a new run resets it. The waves
mode has no progression.

- **XP**: your kills (Punk 10, Gunslinger 14, Drone 12, Razor 60, +5 by finisher) and perfect parries
  (+2). A level-up waits for a quiet moment: once the room is cleared and calm for half a second, the
  game pauses and shows 3 upgrade cards. **Left/right** choose, **X** takes it. Upgrades and implants
  go onto the player through `progress_apply_mods()` (damage, poise damage, move, max HP, crit, RAM max).
- **Loot**: credits are added at once ("+12 CR" floats up). RAM/HP pickups and rare weapons or implants
  fall on the floor: walk over them (they fly to you within 24 E). RAM/HP stay while you are full and
  vanish after 10 s; items never vanish and come along when you leave the room. A mono hammer goes
  into the 2nd melee slot (down switches), a shotgun replaces the pistol.
- **Shop**: in the shop room walk up to the merchant and press **X**. **Up/down** pick, **X** buys,
  **square** rerolls the implant and special slot, **circle** leaves, **L/R** switches to the
  **CYBERWARE** tab: **X** installs an owned implant into its slot (Optik, Koerper, Nerven; capacity
  12) or removes it. Medkit +40 HP, RAM chip +5 RAM, upgrade chip = one more card offer.
- **HUD**: bottom right: level, XP bar ("LV UP" blinks while one waits), credits, CW installed/owned.
- **Bot and gate**: the test bot takes the first card, buys what it can afford, installs what fits,
  shoots hovering drones and walks to the next door (via the shop). `tests/test_run_gate.c` lets it play
  16 whole runs headless and checks that none stalls; it prints the average run length.

All upgrade and implant effects, including the magazine, dash charges and the rule flags (parry heal,
shock trail, ...), reach the combat core through `progress_apply_mods()` (B16). Flags set with the
debug item UPGRADE RULES stay on when the progression applies its mods.

## B17-pacing: run pacing and build bots (Phase 2)

Build 17 makes a run long enough for the Phase 2 gate (proposals R56-R70 in `docs/RUN_SPEC.md` 12).

- **Areas**: every area has a tier from 0 (start) to 4 (exit), taken from its depth relative to the
  exit. Start, combat and elite areas hold 5 waves, the exit 6 (boss-like: a Razor in each of the last
  two); the elite's Razor comes with its last wave. Wave budgets rise inside an area and with the tier;
  bodies per wave grow from 4 to 6 and shooters from 0 to 2 per tier. Enemies get +45 % HP per tier.
  A run has 18-26 waves and about 100 enemies.
- **Breathers**: 90 frames between two waves; clearing an area heals half the HP bar (once per area).
- **Levels**: XP from level L to the next is `70 + 40 x (L - 1)` (replaces R3): 8-10 level-ups per run.
- **Bot policies** (`src/game/bot_build.c`): FIRST (old behaviour), MELEE (damage, poise, heavy wave,
  parry heal, mono hammer, Scythe arm blade) and GUN (magazine, bullet reflect, crit, shotgun,
  Daten-Optik). The bot walks the offer screen to its card, buys and rerolls in the shop, swaps worse
  implants for better ones, and routes through every combat area, a last shop visit and then the exit.
- **Gate test** (`tests/test_run_gate.c`): 32 runs per build policy; checks no stalls, 20-90 % wins,
  bot time 7-11 min of won runs, a human estimate of 15-20 min (1.7 x bot time + 5 s per offer + 30 s
  per shop visit, factor measured against the B5 hardware playtest), 6-10 level-ups, at least 2
  purchases and clearly different builds. The real gate (a person plays 15-20 min on the PSP) is still
  an open hardware playtest.

## Enemy art (Phase 3)

Final-size enemy sprites from docs/ASSETS.md 5.2, drawn by code (no image AI): Street Punk,
Gunslinger, Shield bearer, Razor (64x64 cells, 5 directions s/se/e/ne/n, death in s/e) and the
Machine Division drone (48x48 cells, s/e/n, blob shadow centred on row 40). The humanoids share one
parametric 3D skeleton (`tools/art/enemy_body.py`, poses in `tools/art/enemy_anims.py`, rasteriser
in `tools/art/enemy_rig.py`), so every frame and direction keeps the same proportions; feet touch
row 58 at column 32 in idle. Regenerate with `python3 -m tools.art.enemy` (writes
`assets/fix/enemy/` and `docs/previews/enemy.png`); tests with `make test-tools`.

## Test in PPSSPP

```bash
make clean && make AUTOTEST=1
scripts/ppsspp_autotest.sh
```

Plays a script (walk, lock-on, parry, Overdrive, finisher, waves, pause, death, restart), writes
yes/no checks to `shots/autotest.log` and frames to `shots/*.bmp`. Build the normal EBOOT again
(`make clean && make`) before copying to the PSP.

## Upgrade and cyberware rules (Phase 2)

Build 16 (`B16-rules`) makes every `PlayerMods` field and flag change the fight (proposals V46-V60 in
COMBAT_SPEC 22). `src/progress/apply.c` maps all of them onto `ActorMods` (and re-applies the R19 caps);
the rules live in `src/combat/rules.c` and read only the carrier's modifiers, so enemies follow them too.

- Numbers: Overdrive drain %, world factor in the own Overdrive (Phantom 0.15; the slowest of several
  Overdrives wins, F1 unchanged), RAM regen %, max RAM, armor, magazine (pistol +4 per stack, other guns
  pro rata), dash charges (3 with Zweiter Puls), both parry windows +n frames, parry heal, finisher RAM,
  Overdrive per kill inside Overdrive.
- Rules: shock trail behind a dash (8 per stack, 40 frames), bullet reflection (parried bullets fly back
  at the shooter), shock wave of a fully charged heavy (12 damage, 25 poise, 72 E all around), weak spots
  (back and attack startup always crit), Scythe arm blade lunge on D-pad left (90 frame cooldown).
- The quickhack effects now are statuses: Block Weapon -> WEAPON BLOCKED, Jam Optics -> OPTICS JAMMED,
  Overdrive Break -> new NO OD status (300 frames). Same durations as before.
- Graybox: blue trail line, yellow wave ring, pink reflected bullets, pink arm blades, yellow weak-spot dot
  on enemies' backs (`src/game/draw_rules.c`).

Controls: D-pad left = arm blade (with the Scythe implant; while up is held, left still picks the hack).
Debug menu (Select) -> UPGRADE RULES: OFF / PARRY HEAL / SHOCK TRAIL / BULLET REFLECT / HEAVY WAVE /
WEAK SPOTS / ARM BLADE / ALL switches the rules on the player for testing.

## Art: world textures, props, NPCs and neon (Phase 3)

Code-drawn pixel art at final size (ASSETS.md 5.4 and 5.5), regenerated with
`python3 -m tools.art.world` and `python3 -m tools.art.prop` (output in `assets/fix/world/` and
`assets/fix/prop/`, contact sheets in `docs/previews/world.png` and `docs/previews/prop.png`).
Textures are drawn with wrap-around (`tools/art/world_common.py`), so they tile seamlessly; the world
preview shows every tile 3×3. Files with two states use suffixes: `tex_door_module_closed` /
`_open`, `tex_skyline_far_a` / `_b`, `neon_sign_<x>` / `neon_sign_<x>_off`. `prop_lantern` is a
2-frame strip, `npc_*_s` are 4-frame idle strips (64×64 cells, feet on row 58).
`tex_floor_asphalt_a` stays a ChatGPT source in `assets/src/world/` for the converter.
Tests: `make test-tools`.
## Player art (Phase 3)

`python3 -m tools.art.player` draws every player asset of docs/ASSETS.md 5.1 by code into
`assets/fix/player/` and a contact sheet `docs/previews/player.png`; `make test-tools` checks them.
One parametric 3D skeleton (`tools/art/player_rig.py`: 2-bone IK, coat as an open cone with red
lining, spiky hair, red visor) is rendered by a tiny z-buffer pixel renderer
(`tools/art/player_render.py`: capsules, triangles, boxes, 3-4 tone palette ramps, light from the top
left, 1-px navy outline and ink lines) for the 5 screen directions; the key poses of all animations are
in `tools/art/player_anims.py`. Conventions for the engine: 64x64 cells, feet on row 58, body centred
on column 32. `player_anchors.json` lists both hand pixels per frame (`gun` = where the grip of a
`weapon_*` sprite goes; that grip is pixel (16, 8) of each 32x16 weapon cell). Shared animations
(idle, run, dash, guard, parry, hit, ...) hold the katana in the right hand; `player_shoot` aims with
the left arm, `player_armblade` uses the right forearm with the katana put away.

## Build 18: sprite pipeline

`make assets` runs `python3 -m tools.sprite_pack`: every PNG in `assets/fix/**` (finished pixel art;
it wins over a file of the same name in `assets/src/**`) and `assets/src/**` (ChatGPT sources: magenta
or transparent background cut away, scaled to the cell, quantised, textures made tileable) is packed
into **one archive `assets/build/chrome.pak`** (swizzled power-of-two pages: T4 for characters, effects
and icons, T8 for world textures; 32-bit ABGR CLUTs, index 0 transparent; Adler-32 checked; format in
`tools/sprite_pack/pak.py`). It also writes `assets/build/xmb/ICON0.PNG`, `PIC0.PNG`, `PIC1.PNG`,
which the EBOOT packs when they exist. `python3 -m tools.sprite_pack --testdata` builds from the
placeholder set in `tools/sprite_pack/testdata` instead.

`make` (PSP) copies the pak to **`dist/PSP/GAME/CHROME/chrome.pak`**. On the Memory Stick it goes
next to the EBOOT: `ms0:/PSP/GAME/CHROME/EBOOT.PBP` and `ms0:/PSP/GAME/CHROME/chrome.pak`. The game
reads it once at boot (one open, read, close); without it, or for any sprite it lacks (boss phases 2
and 3, shield enemy, ...), the graybox shapes are drawn as before. The boot log lists the pak size,
pages and the VRAM split; the 600-frame log line adds sprites drawn and texture binds.

Runtime: `src/core/pak.c` (parser, host-tested), `src/core/pak_file.c` (PSP file layer),
`src/game/anim.c` (which strip and frame for an actor; data table, 8 direction sectors with
sw/w/nw mirrored, frames spread over each action's startup/active/recovery; host-tested),
`src/game/draw_sprites.c` (feet-anchored camera-facing billboards, 1 texel = 1 pixel, depth-tested,
hit flash, Overdrive afterimages, slash effects tinted by code, gun overlay at the hand anchor,
corpses, textured floor; draws sorted by page). Tests: `make test`, `make test-tools`.

## Build 20: Infiltration mode, drone rework, hold to fire

`make clean && make SHOTS=1 && cp assets/build/chrome.pak . && scripts/ppsspp_autotest.sh 90` runs fixed scenes
(start room, shop, far corner, pillar room, fight) in PPSSPP's software renderer and writes `shots/*.bmp`.
It checks how the art looks only; frame times and memory come from the PSP. Build without `SHOTS=1`
before copying to the stick.
