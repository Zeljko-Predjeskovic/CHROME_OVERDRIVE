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
  2 game hours, at mission start and end, and on leaving for the title.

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
