# CHROME//OVERDRIVE – Open city ("NEON ROW") spec v1

The open city is the game's centre. You walk one district, talk, hack and explore, and that is where
the runs and infiltrations come from. There is no fighting in the city.

The user approved C1–C40 on 2026-12-23:
- missions come from quest-giver NPCs, places you enter, and a job board;
- the hideout becomes a building in the city;
- one district to start with;
- dialogues with choices and faction reputation;
- vendors and clinics in the city;
- hacking and exploring;
- day/night and life on the streets.

New ideas are numbered proposals (C41 and up) that wait for approval.

## 1. Flow

- **C1 Mode.** `GAME_MODE_CITY` is appended after `GAME_MODE_HUB`. Title → city, and the player
  stands outside the hideout door.
- **C2 Hideout.** The hideout door (entity `hideout_door`) leads into the existing hub room
  (`hub_enter`). The hub gets an exit station **STREET** that leads back to the city, in front of the
  door. The hub's mission terminal stays as a quick start, and missions started there return to the
  hub as before.
- **C3 Missions from the city.**
  - A mission starts in one of three ways: an NPC's job offer you accepted, the job board, or an
    entrance entity of kind `run` / `infil`.
  - It starts the existing run (`run_start`) or infiltration (`sf_start`) with a seed and parameters
    from the job.
  - When it ends, won or lost, the player comes back to the city **at the entrance they left
    from**. The job is resolved there (C22), and the summary appears as a city overlay. DATA and meta
    are counted as in the hub (`hub_on_run_end` / `hub_on_infil_end` rules).
- **C4 No combat.**
  - In the city □ △ ○ × do nothing violent.
  - × or ↑ interacts with the thing in reach. ↑ held opens the hack choice on a hackable thing in
    reach (C30).
  - Start pauses, with the map, the journal (active job, flags met) and the controls.
  - The player walks and runs with the same movement as in a run (run with the stick fully tilted).

## 2. The district (data/city/*.json → src/gen/city_gen.c)

- **C5 Size.** One district, `CITY_TW` × `CITY_TH` = 160 × 160 tiles of 16 E (2560 E square). There
  is no streaming: the whole district is const data in the EBOOT, and only what the camera sees is
  drawn.
- **C6 Ground.** One byte per tile (`CityGround`): void (blocked), road, sidewalk, crosswalk, plaza,
  alley, park and water (blocked). JSON stores it as 160 strings of 160 characters:
  - `' '` void
  - `'='` road
  - `'.'` sidewalk
  - `'#'` crosswalk
  - `':'` plaza
  - `','` alley
  - `'"'` park
  - `'~'` water
- **C7 Buildings.** Rectangles `{x, y, w, h}` in tiles, plus:
  - `height` in E (16–240);
  - `style`: facade texture set 0..7 (C33);
  - `roof`: 0..3;
  - an optional `sign`: a neon sign sprite on the facade facing the camera.

  A building blocks movement. It is drawn as a textured box with lit windows at night.
- **C8 Entities**, each with a unique `id`, a position in E and `dir` 0..7. Kinds:

| kind | what | fields |
|---|---|---|
| `npc` | a person to talk to | `sprite`, `dialogue`, `faction`, `hours` [from, to] |
| `entrance` | a doorway that leads somewhere | `target`: `hideout`, `run`, `infil`, `vendor:<clinic\|weapons\|blackmarket\|shop>` or `warp:<entity id>`; `a` = run tier or infil level, `b` = infil mission (0 codes 1 rescue 2 data) |
| `terminal` | hackable terminal | `a` = RAM cost, `b` = credits reward, optional `lore` (index) |
| `jobboard` | the job board | — |
| `vendor` | a vendor stand you talk to (opens the existing vendor screen) | `target` = `vendor:<type>`, `sprite`, `dialogue` (optional greeting) |
| `camera` | street camera, hackable (C30) | `dir` |
| `door` | locked door, opened by a hack or a flag | `target` = `warp:<entity id>`, `a` = RAM cost |
| `shard` | collectible data shard | `a` = lore index |
| `prop` | dressing | `sprite` |
| `spawn` | the player's start (one, near `hideout_door`) | — |

  Every entity may have `flag`: present or usable only when the flag is set, or when it is not set
  with a leading `!`.
- **C9 Lanes.** Polylines in E for life (C35). `kind` is `walk` (pedestrians) or `drive` (cars,
  one-way, along roads); `loop` is true or false. Up to 16 points per lane.
- **C10 Limits.** At most 160 buildings, 192 entities and 48 lanes, the numbers in `src/city/city.h`.
  The validator rejects more.
- **C11 Validation** (`tools/mapgen/city.py`). Hard errors:
  - the grid is the wrong size or has an unknown character;
  - a building outside the map or overlapping another;
  - a duplicate or unknown entity id, an unknown sprite, or an unknown dialogue id;
  - an entity on a blocked tile;
  - a `warp` to a missing entity;
  - not exactly one `spawn` and one `hideout` entrance;
  - any npc, entrance, vendor, jobboard or terminal that cannot be reached from the spawn (8 E grid,
    10 E body) unless its `flag` names a door/warp that leads there;
  - a `drive` lane point off road.

## 3. People, dialogue, jobs (data/dialogue/*.json, data/jobs.json)

- **C12 Factions.** `jackals` (Chrome Jackals, the street gang), `machine` (Machine Division, corp
  security), `fixers` (the fixer network) and `street` (the people of Neon Row). Reputation goes from
  −100 to 100 and starts at 0.
- **C13 Flags.** Named booleans (`[a-z0-9_]+`). The full list is generated from every name used in
  city, dialogue and jobs data, with at most 256 flags.
- **C14 Clock.** Game time in minutes, 0..1439, plus a day counter.
  - One game hour is 30 real seconds, so a day lasts 12 minutes.
  - Night is 20:00–06:00.
  - A mission adds 2 hours, and sleeping in the hideout jumps to 08:00.
  - The clock runs only in the city.
- **C15 Dialogue format.**

```json
{ "format": 1, "id": "vex", "speaker": "VEX", "faction": "fixers", "portrait": "portrait_vex",
  "start": ["greet_job", "greet"],                          // first node whose `if` holds
  "nodes": {
    "greet": { "text": "Neon Row never sleeps. Neither do I.", "if": [],
               "choices": [ {"text": "Got work?", "goto": "work"},
                            {"text": "Later.", "goto": "end"} ] },
    "work":  { "text": "Warehouse on the docks. Machine Division keeps codes there.",
               "do": ["job:offer:dock_codes"],
               "choices": [ {"text": "I'm in.", "do": ["job:accept:dock_codes", "rep:fixers+5"], "goto": "end"},
                            {"text": "Not now.", "goto": "end"} ] } } }
```

  - A node has `text` (at most 4 lines of 38 characters), optional `if` and `do`, and 0–4 choices.
    A choice has `text` (one line), `goto` (a node id or `end`) and optional `if` / `do`. A choice
    whose `if` fails is hidden.
  - Conditions (`if`, all must hold):
    - `flag:x` and `!flag:x`;
    - `rep:<faction><op><n>` with op `>=`, `<=`, `>` or `<`;
    - `night` and `day`;
    - `job:none`, `job:active:<id>` and `job:done:<id>`;
    - `credits>=n` and `data>=n`.
  - Effects (`do`):
    - `flag:+x` and `flag:-x`;
    - `rep:<faction>+n` and `rep:<faction>-n`;
    - `data:+n`, `data:-n`, `credits:+n` and `credits:-n`;
    - `job:offer:<id>` (shows the job card) and `job:accept:<id>`;
    - `open:vendor:<type>` and `open:jobboard`;
    - `time:+<minutes>`;
    - `shard:<n>`.
- **C16 Dialogue UI.**
  - A box at the bottom with the speaker's name in the faction colour, a portrait (64 × 64) when
    there is one, and text that types out (× completes it, × again continues).
  - Choices are picked with ↑/↓ and confirmed with ×; ○ backs out of a choice list (treated as
    `end`).
  - The world keeps running (life, clock) but the player stands still.
- **C17 Jobs format** (`data/jobs.json`, `{format: 1, jobs: [...]}`):

```json
{ "id": "dock_codes", "title": "DOCK CODES", "giver": "npc:vex",   // npc:<id> | board | place:<entity id>
  "kind": "infil", "level": 0, "mission": "codes",                  // or "kind": "run", "tier": 1
  "at": "warehouse_dock",                                           // the entrance where it starts
  "brief": "Get the vault codes out of the Machine Division warehouse.",
  "reward": {"data": 60, "credits": 0, "rep": {"fixers": 10, "machine": -10}, "flag": "dock_done"},
  "if": ["!flag:dock_done"], "repeat": false, "hours": [0, 24] }
```

  A job's `if` uses the C15 conditions.
- **C18 One active job.**
  - Accepting a job sets it active. The HUD shows its title and the marker of its `at` entrance (an
    arrow at the screen edge when it is off screen).
  - Entering that entrance starts the mission. Other mission entrances say "NO JOB HERE" unless they
    are `place` jobs, which offer themselves when you enter.
  - A job can be dropped in the pause journal.
- **C19 Job board.**
  - It lists up to 5 jobs: the `board` jobs whose `if` holds, picked and seeded by the day, so the
    list changes every game day.
  - Each line shows the title, the kind, the danger (tier or level) and the reward.
  - × accepts a job.
- **C20 Seeds.** A job's mission seed is a hash of (day, job id), so retrying the same day replays
  the same map.
- **C21 Repeat.** `repeat: false` jobs disappear once done; `repeat: true` jobs come back the next
  day.
- **C22 Resolve.** A won mission pays the job's `reward` on top of the normal DATA, then sets its
  flag and records `job:done:<id>`. A lost mission pays only the normal DATA and drops the job;
  repeatable jobs can be taken again.
- **C23 Save (meta v3).** The city state joins the meta save: clock, day, reputation, flags, done
  jobs, the active job, shards found, and the doors that have been opened.
  - A version 2 save loads into it as a fresh city, keeping DATA, upgrades and records.
  - The save is written on mission start and end, on sleeping, and every 2 game hours.
  - The atomic save of `meta_store` stays.

## 4. Hacking and exploring

- **C30 City hacks.**
  - Hold ↑ near a hackable entity to see one action. Releasing ↑ starts the upload: RAM cost `a`,
    30 frames, in reach (48 E), and walking out of reach aborts it.
  - The player's RAM refills in the city at +1 per 2 s.
  - What a hack does depends on the target:
    - **terminal:** credits `b` (once per day) and its lore line.
    - **camera:** off for 30 s. Cameras only matter for C31.
    - **door:** opens for good (saved), which reaches hidden places.
    - **billboard prop with `hack: true`:** flips its picture, for fun and a `street` reputation +1
      once.
- **C31 Heat (light).**
  - Hacking while a working camera sees you raises heat, which shows as a small bar.
  - At full heat a Machine Division drone patrol follows you for 30 s and blocks entrances, with no
    fight; standing in an alley or entering the hideout clears it.
  - Heat decays by itself.
- **C32 Shards and lore.** 12 data shards in `data/lore.json` (`{format: 1, lore: ["…"]}`). Picking
  one up shows its text and keeps it. The records wall in the hideout lists the shards found.

## 5. Look and life

- **C33 Drawing.**
  - The same isometric camera as the run rooms.
  - Ground tiles are textured (`tex_city_*`). Buildings are boxes with facade textures (`tex_facade_<style>_day/_night`) and a roof colour.
  - Only buildings and tiles inside the view are drawn, sorted back to front with the sprites.
  - Buildings that hide the player become see-through near the player (alpha 0.35).
- **C34 Day and night.**
  - The world tint follows the clock: warm day, orange dusk, deep blue night.
  - At night windows light up, neon signs switch from their `_off` variant to on, street lamps glow
    (an additive sprite), and there are fewer pedestrians but more Jackals.
- **C35 Life.**
  - Pedestrians walk the `walk` lanes, at most 24 on screen. Cars drive the `drive` lanes, at most 8.
  - Density follows the hour.
  - Cars stop for the player on the road, and pedestrians step around the player.
  - Pedestrians are sprites `civ_<a..f>`. Cars are `car_<a..c>`, drawn in 5 directions and mirrored
    like the other sprites.
  - Life is drawn but has no collision with the player beyond the stopping and stepping aside.
- **C36 Music.** New tracks `MUS_CITY_DAY` and `MUS_CITY_NIGHT`, which cross-fade with the clock;
  dialogue keeps the music.
- **C37 Budget.** A city frame stays under 8 ms update + draw on the PSP-3000 at 333 MHz. That allows
  at most 600 drawn ground tiles, 40 building boxes, 48 sprites and 3 texture pages per frame. The
  picture test and the 600-frame log line show the counts.

## 6. Content of district 1 "NEON ROW" (ids every agent uses)

- **C38 Cast** (sprite, dialogue id, faction):
  - **VEX**, fixer: `npc_fixer_s`, `vex`, fixers. Main quest giver, at the plaza.
  - **ROOK**, Jackal lieutenant: `npc_rook_s`, `rook`, jackals. In the alley bar; gives runs.
  - **GLITCH**, netrunner: `npc_glitch_s`, `glitch`, street. On the rooftop behind a hacked door;
    teaches hacking and gives infiltrations.
  - **UNIT 7**, Machine Division defector: `npc_unit7_s`, `unit7`, machine. Night only, under the
    overpass.
  - **OLD HAN**, ramen cook: `npc_han_s`, `han`, street. Hints and lore; ramen heals.
  - **DR. MARA**, street doc: `npc_cyberdoc_s`, `mara`. A vendor stand, clinic.
  - **BRICK**, arms dealer: `npc_merchant_s`, `brick`. A vendor stand, weapons.
  - **MOTH**, black market: `npc_moth_s`, `moth`. Vendor, night only.
- **C39 Places** (entity ids):
  - `hideout_door` and `spawn`;
  - `board_plaza` (job board);
  - `alley_gate` (run, tier 1), `scrapyard_gate` (run, tier 3);
  - `warehouse_dock` (infil, level 0), `tower_lobby` (infil, level 2, flag `tower_pass`);
  - `metro_stairs` (warp to `metro_platform`);
  - `roof_door` (door to `roof_glitch`);
  - 4 terminals `term_*`, 5 cameras `cam_*`, 12 shards `shard_01..12`.
- **C40 Jobs to start with:** 10 jobs, at least 3 from VEX, 2 from ROOK, 2 from GLITCH and 3 on the
  board. Together they lead from the docks to the tower, a short story: who is buying Machine
  Division codes, and why the Jackals are scared.

## 7. Who builds what (B23 swarm)

| Part | Files |
|---|---|
| CORE | `src/city/city_map.c`, `tools/mapgen/city.py`, `src/gen/city_gen.*`, `data/city/neon_row.json`, `src/game/city_flow.c`, mode, title, hub exit, mission round-trip |
| RENDER | `src/game/draw_city.c/.h`, day/night tint, picture-test scenes, budget counters |
| SYSTEMS | `src/city/world.c`, `dialogue.c`, `jobs.c`, meta v3, `tools/mapgen/{dialogue,jobs,flags}.py`, `src/gen/{dialogue,jobs,flags}_gen.*`, dialogue / job board / journal UI (`src/game/draw_talk.c`), `data/dialogue/*`, `data/jobs.json`, `data/lore.json` |
| LIFE | `src/city/life.c`, `src/city/cityhack.c`, heat, shards pickup, city music tracks |
| ART | `tools/art/city*.py`: ground and facade textures, street props, cars, civilians, the new NPCs, portraits, dialogue frame, job board, markers |
| WORKSHOP | `tools/editor/web/js/tabs/city.js`, `dialogue.js`, `jobs.js` + lib modules |

Shared headers (contract; append-only for anyone but their owner):

| Header | Owner | Contents |
|---|---|---|
| `src/city/city.h` | CORE | the map |
| `src/city/world.h` | SYSTEMS | |
| `src/city/dialogue.h` | SYSTEMS | |
| `src/city/jobs.h` | SYSTEMS | |
| `src/city/life.h` | LIFE | |
| `src/game/city_flow.h` | CORE | |
| ~~`src/city/city_stubs.c`~~ | — | removed at the B23 integration: every symbol has its strong definition |

## 8.1 Proposals (CORE)

Built this way in the CORE branch; they wait for approval like every proposal.

- **C41 District JSON.** `data/city/<name>.json`, format 1: `name`, `title`, `note`, `ground` (160
  strings), `buildings` `[{x, y, w, h, height, style, roof, sign?}]` (tiles), `entities` `[{id, kind,
  x, y, dir, sprite?, dialogue?, faction?, hours?, target?, a?, b?, flag?, hack?, lore?}]` (E; `lore` =
  a terminal's lore index, −1 when missing) and `lanes` `[{kind, loop, points: [[x, y], ...]}]` (E).
  Issues give `at` in E, as the WORKSHOP editor expects. Every kind on a blocked tile is an error, and
  a drive-lane point may lie on road or crosswalk. `city.dumps` writes one ground
  row, building, entity and lane per line, so the editor saves byte-identically.
  `tools/city_author.py` wrote Neon Row once (fixed seed); from then on the JSON is the source.
- **C42 Ids.** An NPC's or vendor's entity id is its dialogue id (`vex`, `rook`, `glitch`, `unit7`,
  `han`, `mara`, `brick`, `moth`), so `npc:<id>` in jobs and `ent` in `dlg_start` agree. The warp
  targets of C39 are entrances that lead back: `metro_platform` → `metro_stairs`, `roof_glitch` →
  `roof_door`.
- **C43 Reach rule.** An entity counts as reached when a free point of the 8 E grid (10 E body) lies
  within 28 E of it, from the spawn on foot and through every reached warp or door, whether locked or
  not. Shards and doors must be reachable too. Props and cameras need not be. Drive-lane points may lie
  on road or crosswalk.
- **C44 Presence.** `hours` [from, to): `from == to` or [0, 24] means always, and `from > to` wraps
  midnight. `city_ent_present` gives the flag callback the name without `!`. A taken shard (world
  shards bit `a`) is not interactable. A door is open when its world doors bit is set (its order among
  the doors), or when it has a flag that holds.
- **C45 Input.** × uses the thing in reach when pressed. ↑ uses it when released before 12 frames,
  because a longer hold is LIFE's hack (`life_hack_input` runs first). Any other button does nothing.
  Start pauses. Pause: L/R switch MAP / JOURNAL / CONTROLS (`CityState.pause_tab`), □ in the journal
  drops the active job (`meta.city.job = -1`), △ asks, a second △ goes to the title (saved), and Start
  or ○ goes back to the game.
- **C46 Mission hooks.** `run_start_tier(g, seed, tier)`: tier t adds t − 1 to every room's tier,
  clamped to 4 (enemy HP, boss scale; the waves stay the seed's). `sf_start_job(g, seed, level,
  mission)`: the infiltration starts on floor `level`, so a level 2 job is one hard floor, and the seed
  is stepped until the first floor has the job's mission. The hub's `run_start` and `sf_start` behave
  exactly as before (gate lines unchanged).
- **C47 Return.** When a mission from the city ends, `hub_enter` notices `city.from_city` and calls
  `city_on_mission_end` instead. That covers death, a win, the report's × and the H23 abandon. The
  player stands in front of the entrance, which is 20 E out along its `dir`. Leaving the hideout by
  STREET, or the city summary closing, clears `hub.sum`, so no summary shows twice.
- **C48 City credits and vendors.** In the city, `g->pf` is the city's Progress (vendor screens,
  credits for SYSTEMS / LIFE effects). It is created on the first vendor visit and its rolls are
  re-seeded each game day. A mission start keeps `pf.p.credits` in `CityState.credits` and the
  Progress starts again afterwards. Implants bought in the city do not carry into a run yet. Proposal:
  move the city's Progress into the meta save (v3+).
- **C49 RAM.** The city does not refill RAM itself: `combat_step` (the stick-only step) already
  regenerates 1 RAM per 120 frames, which is the C30 rate. The save request (`meta_dirty`) comes every
  2 game hours, at mission start and end, on entering the hideout and on leaving for the title. The mission time (+2 h) is added by `jobs_on_mission_end` only (C66).

## 8.4 Proposals (LIFE)

Numbers and behaviour as built in B23 (`src/city/life.c`, `src/city/cityhack.c`), and what the other
parts should do with them. They wait for approval like C41 and up.

- **C70 Terminal lore.** C8 gives a terminal an optional `lore` index, but `CityEnt` has no field
  for it. CORE adds `int8_t lore` (−1 = none); LIFE then shows `lore_text(lore)` after the credits.
  Today a terminal hack shows only "+<b> CR".
- **C71 Hideout during a patrol.** `life_blocks_entrances` is 1 for the whole patrol. CORE lets the
  `hideout_door` through anyway (C31: the hideout clears the heat) and calls
  `life_enter_hideout(g)` on entering it. `life_init` clears heat and the patrol too, so calling
  `life_init` on every `city_enter` is enough.
- **C72 Entity state for CORE and RENDER.** `life_ent_state(g, ent)` returns `LIFE_ENT_GONE` (a
  shard already taken: not present, not drawn), `LIFE_ENT_OPEN` (a door opened by a hack: it
  warps), `LIFE_ENT_OFF` (a looped camera: draw it dark), `LIFE_ENT_FLIPPED` (a billboard: draw
  the `_flip` variant) and `LIFE_ENT_DONE` (a terminal drained today). The HUD draws
  `life_hack_shown(g)` (the one action while ↑ is held) and `life_hack_progress(g)` (0..1 upload).
- **C73 Up: tap or hold.** A tap of ↑ shorter than 12 frames is no hack: `life_hack_input` returns
  0, so CORE may use it to interact (C4). Held 12 frames or more it returns 1 and CORE does nothing
  else with ↑ that frame. While an upload runs it returns 0.
- **C74 City credits.** A terminal pays into `g->pf.p.credits`, the run's purse, which
  `pf_run_start` resets: credits earned in the city are lost at the next mission. SYSTEMS adds a
  saved city purse to `CityWorld` (meta v3), and the vendors and `credits:+n` use it.
- **C75 Saved hack state.** Terminals drained today and billboards that already paid their street
  reputation are kept across `life_init`, but not in the save. A load on the same day lets a
  terminal pay twice. Proposal: two small bitsets in `CityWorld`.
- **C76 RAM in the city.** `life_ram_tick` (+1 per 2 s, from `life_update`) stands down on frames
  where combat's own RAM timer moved. If CORE runs `combat_step` in the city, combat's refill
  (1 per 120 frames) already is C30's rate, and the two never add up.
- **C77 Horn.** Cars count their honks (`LifeState.honks`, once per stop). Done (B23 polish):
  SFX_HORN (two squares a major third apart, 0.32 s) plays with the honk when the car is inside the
  480 x 272 picture of the city camera (`cv_project` from `g->cam_x / cam_y`); off screen it only counts.
- **C78 Density.** Pedestrians near the screen by hour: 4 (23–04), 6 (05), 12 (06), 18 (07),
  24 (08–17), 20 (18), 14 (19), 8 (20), 6 (21), 5 (22). Cars: 6 (02–17), 7 (18 and 01), 8 (19–00). Pedestrians walk 0.45–0.80 E per frame, cars
  drive 2.0–2.8 E per frame. Spawning happens 260–340 E from the player, despawning beyond 480 E;
  when the hour wants fewer, the surplus leaves once it is out of view (> 300 E).
- **C79 Drone sprite.** The patrol drone is drawn with the enemy prefix `drone` (28 E up, orbiting
  40 E around the player). ART may add a smaller `drone_mini`, and LIFE switches to it.
## 8.2 Proposals (RENDER)

These wait for approval; the code already does what each one says, so a "no" is a small change.

- **C50 Draw order.** The city's 3D pass draws with the depth test off, back to front. Buildings and
  sprites are sorted together by footprint (`cv_order`, `src/game/city_view.c`). One item comes after
  another when it stands beyond one of the other's near faces (+x or +y, the camera side); when both
  or neither do, the nearer centre wins. Only pairs that overlap on screen are ordered. Among the items
  that are free to go next, those on the page already bound go first, so texture binds stay low.
  Cycles are broken at the back-most item.
- **C51 Texel scale.** One ground texture (32 × 32) per tile (16 E). Facades and roofs use 64 texels
  per 44 E, both ways (A10: about 1 texel per pixel, like the sprites), so one floor (32 px) is 22 E.
  Facade rows start at the ground. Quads cover at most two texture repeats, because u16 UVs reach 2.0.
- **C52 Lane-line texture convention.** `tex_city_road_line` has its line along the top edge (v = 0).
  A road tile gets it on the side where a sidewalk borders it and both neighbours along that edge are
  road, crosswalk or off the map, rotated in quarter turns (0 = −y, 1 = +x, 2 = +y, 3 = −x).
  `tex_city_crosswalk` is drawn unrotated when the road runs along y and turned a quarter when it runs
  along x.
- **C53 Tint curve.** Vertex-colour multipliers: 00:00–04:30 night (96, 110, 190); 06:00 dawn
  (220, 165, 150); 07:30–16:30 day (255, 250, 240); 18:30 dusk (255, 165, 105); 20:00
  (120, 116, 196); back to night at 24:00. The tint is linear between these keys, at most 2 steps
  per game minute. Lit night facades take half the tint (their windows stay bright), neon at night is
  untinted, and the player gets 35 % less tint so they stay readable.
- **C54 Sign placement.** The neon sign hangs on the longer of the two camera-facing facades, centred,
  at half the building's height (10–60 E). By day the renderer draws `<sign>_off` if it exists, else
  the sign with the day tint. At night an animated sign cycles its frames every 12 frames.
- **C55 Lamps.** A prop whose sprite name contains `lamp` glows at night with `prop_lamp_glow`
  (additive, same anchor as the lamp). Without that sprite it gets a warm additive light pool.
- **C56 Minimap.** The minimap is a 256 × 256 T8 page, one texel per tile, ground colours plus a
  colour per building style. It is built once, the first time a district is drawn, and never
  rewritten (the page may be in VRAM). The HUD shows 64 × 64 tiles around the player, north up (2D
  sprites cannot rotate), plus the player and a blinking job target.
- **C57 Budget reality.** The C37 limit of "3 texture pages" cannot hold. With 8 ground textures,
  the facade sets, the roofs and the sprite atlases, a frame binds 5–9 pages (picture test: 5–9 binds,
  1–6 page changes along the order). The proposal is to read C37 as "binds ≤ 16" and keep the GE cost
  in check (about 6.5 µs per bind, so ~0.1 ms). This needs a hardware run to confirm.
- **C58 Life fallback directions.** When a life sprite lacks the needed direction, the renderer tries
  anim.c's fallback order. A standing pedestrian without `_idle_s` shows frame 0 of `_walk_s`. A parked
  car (not moving) keeps its last direction and shows frame 0.
- **C59 Engine hooks used by RENDER (append-only).** `gfx_depth_test(on)` in `gfx.c`;
  `draw_sprites_pak()` and `draw_sprites_gu_page()` in `draw_sprites.c`; one log line `city: …` in the
  600-frame block of `main.c`; `draw_frame` hands `GAME_MODE_CITY` to `draw_city`.
## 8.5 Proposals (ART)

| Id | Proposal |
|---|---|
| C80 | **Page limit.** The city adds 49 pages (pak 80 → 129 pages, 3894 → 4353 KB). `GFX_PAGES_MAX` is 96, so `draw_sprites.c` drops pages 96–128 silently. The build keeps the run safe: city pages are packed after every run page (`build.py`: `priority()` puts `spec.is_city` names last, city T8 sprites get their own atlas group), so pages 0–79 are byte-for-byte what the run had. Inside the city block the order is `spec.CITY_ORDER`: ground, dialogue/job UI, the five NPCs, portraits, props, day facades, civilians, cars, roofs, night facades. Today only the first 16 load (ground, UI, NPCs, `portrait_brick`, props). Fix, pick one: (a) raise `GFX_PAGES_MAX` to 160 (one line, ~64 more `s_page` slots; pages beyond VRAM are already read from RAM), or (b) two page sets: run pages always, city pages loaded only while in the city (frees RAM in a run). (a) is enough for B23. |
| C81 | **VRAM.** VRAM is full with run pages (41 pages, 1168 KB, 0 KB free) before and after; the whole city draws from RAM (448 KB). If the city frame rate suffers, swap: in the city, upload the 8 ground textures and the day or night facade set (8 × 4 KB) instead of combat pages (effects, weapons). |
| C82 | **Portrait pages.** Each portrait is its own T4 page (own 15-colour CLUT), 8 tiny pages. A "portrait" family with shared CLUT bins, or packing portraits T8, would cut 6–7 pages. |
| C83 | **Road line orientation.** `tex_city_road_line` has the dashed line on the TOP edge (rows 0–2), running along u; turn the tile in quarter turns for the side it belongs to. It repeats along u only (its v wrap is not seamless by design). |
| C84 | **Lamp glow.** `prop_lamp_glow` (64 × 32, warm dithered ellipse) is meant to be drawn under each street lamp at night only, additive or as a plain sprite behind figures. |
| C85 | **Job arrow.** `hud_job_arrow` frame = `round(angle / 45°) & 7`, angle measured clockwise from screen east (screen y down). |
| C86 | **Night facades by time.** Facades swap `_day` → `_night` at 20:00 (C14); since both share the window grid, a cross-fade (draw night with rising alpha 19:30–20:30) needs no extra art. |
## 8.6 Proposals (WORKSHOP)

What the CITY, DIALOGUE and JOBS editor tabs assume where C5–C32 leave room. They wait for approval;
the JS mirrors (`tools/editor/web/js/lib/{city,dialogue,jobs}_model.js`) follow them today, and the
Python validators should match them or the mirrors get adjusted.

- **C90 Editor routes.** `/api/maps/city/<name>` (data/city) and `/api/maps/dialogue/<id>`
  (data/dialogue; the file name is the doc's `id`, not `name`) validate through
  `tools.mapgen.kind_module("city" | "dialogue")` and write with the module's `dumps(doc)` when it
  has one (501 while the module is missing). `/api/data/jobs` and `/api/data/lore` read and write
  data/jobs.json and data/lore.json (validated by `tools.mapgen.jobs` / `lore` when present; their
  `dumps` writes too). `/api/meta` adds `city` (tile, map size, limits, ground legend, entity kinds,
  targets, vendor types, lane kinds, read from `src/city/city.h`), `factions` (world.h),
  `dialogue_ids`, `job_ids`, `npc_ids`, `city_ents` (`{id, kind, target, dialogue, city}`), `flags`
  (every flag named in city, dialogue and jobs data), `city_maps` and `lore_count`.
- **C91 City file keys.** `{format: 1, name, ground: [160 strings], buildings: [{x, y, w, h, height,
  style, roof, sign?}], entities: [{id, kind, x, y, dir, sprite?, dialogue?, faction?, hours?, target?,
  a?, b?, lore?, hack?, flag?}], lanes: [{kind, loop, points: [[x, y] E …]}], note?}`. Optional
  fields are left out when unset. If CORE's city.py names them differently, `CITY_KEYS` /
  `ENT_KEYS` in city_model.js follow.
- **C92 Byte-identical files.** The editor never reorders keys and keeps unknown ones: load → save
  gives the same text (2-space JSON + newline, D101); a key added in the editor goes to its place in
  C91's order.
- **C93 Reachability details (C11).** Body centres on the 8 E grid (multiples of 8 E), body = a
  10 E box against blocked ground and buildings, 4-neighbour BFS from the free point nearest the
  spawn. Entrances and doors with `warp:<id>` continue the search at their target once their own
  spot is in reach. "Reached" = a reached point within `CITY_REACH` (36 E). An unreachable npc,
  entrance, vendor, jobboard or terminal is an error; with a `flag` it is a warning; unreachable doors
  and shards are warnings. The spawn more than 96 E from the hideout door is a warning.
- **C94 Entity rules the mirror checks.** Ids `[a-z0-9_]+`, dir 0..7, hours `[from, to]` 0..24
  (from > to wraps midnight, `[0, 24]` = always), run tier 0..4, infil level 0..2, mission b 0..2,
  RAM cost 0..9, lore index 0..31, npc and prop need a sprite, a door's target is `warp:<id>`, a
  vendor's is `vendor:<type>`. "An entity on a blocked tile" holds for every kind, props and cameras
  too. A drive point may lie on road **or crosswalk**. Issue `at` is in E.
- **C95 Dialogue details.** Text wraps at words to 38 columns (`\n` breaks a line); a word over 38 is
  an error. A choice is one line of at most 38. `end` is not a node id. Unreachable nodes, a last
  start node with conditions and a node whose every choice has `if` are warnings. Conditions and
  effects follow C15 exactly (`credits>=n` only, `time:+n` only); unknown job ids are errors once
  data/jobs.json exists. Graph positions live in an optional `_layout: {node: [x, y]}` key — if the
  validator refuses unknown keys, it should ignore keys starting with `_` (or we move them to a sidecar).
- **C96 Preview assumptions.** Ground textures `tex_city_<ground name>` cover 32 E per image, facades
  `tex_facade_<style>_day|_night` 48 E per image across; signs `neon_sign_*` with their `_off`
  variant by day; entities without a sprite use `prop_terminal`, `prop_jobboard`, `prop_camera`,
  `prop_door_locked`, `prop_shard`. Missing images are drawn as grayboxes and listed. RENDER's real
  numbers replace these constants in tabs/city.js.
- **C97 Job limits.** Title at most 20 characters (one board line), brief at most 3 lines of 38
  (the job card), at most 64 jobs (`WORLD_JOBS_MAX`), reward rep −100..100 per known faction, data
  and credits ≥ 0. A `place:` giver should be its own `at`; an infil job at a run entrance (or the
  reverse) is a warning.
- **C98 Story order.** A job depends on another when its `if` has `flag:<x>` with x = the other's
  `reward.flag`, or `job:done:<id>`. Negated flags are not dependencies. A cycle is a warning (no job
  on it can ever be offered).
- **C99 Lore.** Each shard text at most 6 lines of 38; more than 32 shards (`WORLD_SHARDS_MAX`) is an
  error, any count other than 12 a warning.

## 8.3 Proposals (SYSTEMS)

Implemented as described in B23 SYSTEMS; they wait for approval like every proposal.

- **C60 City purse.** `CityWorld.credits` (int32, 0..9 999 999, saved) is the city's money: terminal
  hacks (LIFE, C74), `credits:` conditions and effects, job rewards. `world_take_credits()` empties it
  and returns the amount; the run start adds it to the run purse (`g->pf.p.credits` after
  `pf_run_start`): CORE when it starts a mission from the city, and the hub quick start
  (`hub_apply_run_start`) if wanted. Until one of them calls it the purse only grows.
- **C61 Stable ids.** A job's index is its place in `data/jobs.json` and a flag's id its place in
  `data/flags.json`; both are saved bits, so new jobs go at the end and flags are never reordered.
  `make data` appends every new flag name used in city, dialogue or jobs data to `data/flags.json`
  (sorted); `--check` reports it out of date until then. Flags only C code uses must be listed there
  by hand.
- **C62 Negation.** `!` in front of any C15 condition negates it (`!job:none`, `!night`,
  `!job:done:x`); `!flag:x` stays as it was.
- **C63 Flag labels.** A flag in `data/flags.json` may have a `label`; the pause journal lists the set
  flags that have one ("TOWER PASS", "MET GLITCH").
- **C64 Job card.** `job:offer` shows the card once the node's text has typed out (only when the job
  can be taken and is not already active). A place job's card appears when its entity is entered;
  after X the job is active and entering again starts it.
- **C65 Entrances.** Without an active job every run / infil entrance runs a default mission from
  its `a` / `b` with the seed of (day, entrance id); with a job, the other entrances say
  "NO JOB HERE".
- **C66 Mission time.** `jobs_on_mission_end` adds the 2 hours of C14 for every mission started from
  the city (with or without a job); CORE must not add them again.
- **C67 Vendors in the city.** `dlg_open_vendor()` opens the existing vendor screen exactly as a run's
  merchant does (`g->pf.screen`, `g->pf.vendor`); the city hands input to `pf_update` only while
  `g->pf.screen != PF_NONE`. The screen sells against the run's `Progress` (`g->pf.p`), which is
  stale or empty in the city: proposal: a city `Progress` filled from the purse (C60) on opening.
- **C68 Journal.** `draw_talk` draws the journal in the right half of the pause screen
  (`CITY_SCR_PAUSE`): active job and brief, reputation bars, known flags, shards and purse. CORE's
  pause input calls `jobs_journal_input` first (X twice drops the job).
- **C69 Saves.** Dialogue effects, accepting / dropping / resolving jobs set `meta_dirty`. The save
  every 2 game hours (C23) is CORE's: compare `world_hour` before and after `world_tick`.
- **Format additions:** a choice line is at most 36 characters (38 minus the cursor); a node or
  brief at most 4 wrapped lines of 38, a lore text at most 3. Keys starting with `_` (the editor's
  `_layout`) are ignored by validation and codegen and kept by `dumps()`.
