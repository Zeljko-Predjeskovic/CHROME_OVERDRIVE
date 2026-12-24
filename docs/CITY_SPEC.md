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
| `src/city/city_stubs.c` | — | weak stand-ins, so every part builds alone; each owner replaces their part with strong definitions |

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
