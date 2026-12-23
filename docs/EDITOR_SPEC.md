# CHROME//OVERDRIVE – Editor ("WORKSHOP") spec v1

A local tool to draw maps, check and paint assets and edit enemy data, so the game's content can be
built by hand together. Decisions D1–D20 (approved by the user 2026-12-23: room templates, local web
app, asset browser + checks, pixel editor, enemy data editor). New ideas go in as numbered proposals
(D21 …) and wait for approval.

## 1. Shape

- **D1 Local web app.** `make editor` runs `python3 -m tools.editor` (Python 3 standard library +
  numpy, no pip packages, no npm build). It serves `http://127.0.0.1:8765/` and opens the browser.
  It binds to 127.0.0.1 only. The front end is plain ES modules under `tools/editor/web/` (no
  framework, no bundler), and it reads and writes the repo's files directly.
- **D2 Tabs.** MAPS · RUN ROOMS, MAPS · INFILTRATION, ASSETS, PIXEL, ENEMIES, BUILD. Each tab is one
  module `tools/editor/web/js/tabs/<id>.js` with
  `export default { id, title, mount(root, ctx), unmount?() }`. `ctx = { api, toast(msg, level),
  meta, open(tabId, args) }`. `api` is `tools/editor/web/js/api.js` (§5), and `meta` is
  `GET /api/meta`. `open` switches tab and passes arguments, for example ASSETS → PIXEL with
  `{ path }`.
- **D3 Pure logic is separate from the DOM.** Every rule (validation mirrors, geometry, flood fill,
  palettes, undo stacks) lives in DOM-free modules under `tools/editor/web/js/lib/`. Those modules are
  tested with `node --test tools/editor/test/*.test.mjs` (`make test-editor`). Python parts are tested with
  `unittest` (`make test-tools`).
- **D4 Look.** Dark UI in the game's colours (navy background `#0b0f1e`, cyan `#3ef2ff`, magenta
  `#ff3ea5`, amber `#ffb02e`). Pixel art is always drawn with `image-rendering: pixelated` at integer
  zoom. The shared stylesheet is `tools/editor/web/css/app.css`.

## 2. Content is data, the game gets generated C

- **D5 Source of truth = JSON in `data/`.** Run room templates go in `data/maps/rooms/<name>.json`,
  infiltration levels in `data/maps/infil/<name>.json`, and enemy data in `data/enemies.json`
  (described by `data/enemies.schema.json`). Names are `[a-z0-9_]+`.
- **D6 Generated C, committed.** `make data` runs `python3 -m tools.mapgen` and writes
  `src/gen/rooms_gen.c`, `src/gen/infil_gen.c` and `src/gen/enemies_gen.c`, with declarations in
  `src/gen/*.h`. The generated files are committed, so the PSP build and CI need no Python for them.
  A Python test fails when they are out of date.
- **D7 `tools/mapgen` layout.** One module per kind, `tools/mapgen/{rooms,infil,enemies}.py`. Each one
  has `load_all() -> list[doc]`, `validate(doc) -> list[Issue]` and `generate(docs) -> {path: text}`.
  An `Issue` is `{"level": "error"|"warn", "msg": str, "at": [x, y] | None}`. `at` is in tile
  coordinates for infil, E for rooms, and null for data. `python3 -m tools.mapgen` loads, validates
  (any error → exit 1 and nothing written) and writes. `--check` only reports whether the generated
  files are up to date.

## 3. Run room templates (the generator picks them)

- **D8 Templates, not fixed levels.** `runmap_generate` stays seeded and random. For each room it picks
  a template that fits the room's type and tier, chosen by the seed. If none fits, the room is built
  exactly as before. The same seed always gives the same map.
- **D9 Format** (`format: 1`):

```json
{ "format": 1, "name": "crossfire_yard",
  "types": ["combat", "elite"],          // start combat shop elite exit clinic weapons blackmarket
  "tier_min": 0, "tier_max": 4,
  "weight": 1,                           // relative chance among fitting templates
  "hw": 192, "hh": 176,                  // arena half sizes, E, 150..230, multiple of 8
  "pillars": [ {"x": -64, "y": 32} ],    // 32x32 E blocks, centre, at most RUN_PILLARS_MAX (raised to 8)
  "doors": { "yneg": [-96, 0, 96], "ypos": [0] },   // allowed door centres along x, E
  "props": [ {"sprite": "prop_crate_stack", "x": 200, "y": -190, "h": 0} ],  // dressing, no collision
  "spawns": [ {"x": 0, "y": -120} ],     // optional enemy spawn points; empty = the old spawn rule
  "note": "free text for the team" }
```

- **D10 Room validation.** Hard errors:
  - size out of range;
  - a pillar outside the arena, overlapping another pillar, on the entry spot (`RUN_ENTRY_IN_GEN`) or
    in front of any allowed door;
  - a door that leaves less than the door width to a corner;
  - not every point reachable from the entry with a 12 E body;
  - an unknown sprite or type.

  Warnings: no spawns for combat rooms, very open rooms (no pillar) above tier 2.

## 4. Infiltration levels

- **D11 Templates per floor.** `st_generate(m, seed, level)` picks a hand-drawn level whose `levels`
  contains `level` and whose `missions` contains the floor's mission, chosen by the seed. If none fits,
  it generates as today.
- **D12 Format** (`format: 1`). The grid is 48 × 40 tiles (`ST_TW` × `ST_TH`) and coordinates are tile
  cells.

```json
{ "format": 1, "name": "server_farm", "levels": [0, 1], "missions": ["codes", "data"], "weight": 1,
  "tiles": ["################ … 48 chars", "… 40 rows"],
        // '#' wall  '.' floor  ',' dark floor  'D' locked door  'E' exit
  "start": [3, 36],
  "guards": [ {"kind": "punk", "at": [10, 5], "route": [[10, 5], [20, 5], [20, 12]]} ],  // kind: punk | gunslinger
  "cams":   [ {"at": [15, 1], "dir": 90} ],     // on a floor tile next to a wall; dir in degrees, 0 = +x, 90 = +y (down)
  "objectives": [ {"kind": "terminal", "at": [30, 8]} ],   // terminal vault hostage server keycard cache
  "note": "" }
```

- **D13 Infil validation.** Hard errors: wrong grid size or an unknown character; the border not all
  wall; no exit or more than one exit; start, exit, every objective and every guard waypoint not
  reachable through floor or doors; a mission's objective count different from what the mission
  rules need (the same rules as the `st_generate` levels); limits (`ST_GUARDS_MAX`, `ST_CAMS_MAX`,
  `ST_OBJ_MAX`, `ST_WAYPTS`); a camera not next to a wall; a guard on a wall.

## 5. Server API (`tools/editor/server.py`)

All JSON unless noted. Paths are checked against traversal. The server writes only below `data/`,
`assets/hand/`, `src/gen/` (through `make data`) and `assets/build/` (through `make assets`).

| Method & path | What |
|---|---|
| `GET /api/meta` | `{room_types, infil_missions, objective_kinds, guard_kinds, ai_kinds, props: [sprite names usable as props], palette: ["#rrggbb"…], limits: {...}}` |
| `GET /api/assets` | `[{path: "fix/player/player_idle_s.png", name, group, layer: "hand"\|"fix"\|"src", w, h, cell_w, cell_h, frames, overridden: bool, anchors?}]` |
| `GET /assets/<layer>/<path>` | the PNG bytes |
| `GET /api/assets/check` | `[{path, level, msg}]`, the asset checks (sizes per spec, colour count, seams, anchors) |
| `PUT /api/hand/<path>` | body: PNG bytes → `assets/hand/<path>` (D16) |
| `DELETE /api/hand/<path>` | revert a hand edit (moved to `assets/hand/.trash/`) |
| `GET /api/maps/<kind>` | `[name…]`, kind = `rooms` \| `infil` |
| `GET` / `PUT` / `DELETE /api/maps/<kind>/<name>` | the document (PUT validates and stores even with errors, and returns issues) |
| `POST /api/maps/<kind>/check` | body: a document → `[Issue]` |
| `GET` / `PUT /api/data/<name>`, `GET /api/data/<name>/schema` | `enemies` |
| `POST /api/build/<target>` | target `data` \| `assets` → `{ok, log}` (runs `make data` / `make assets`) |

`tools/editor/web/js/api.js` wraps these calls (one function per row). The tabs use only `api.js`.

## 6. Assets and the pixel editor

- **D14 Asset browser.** Shows every packable image grouped like `assets/fix/` (player, enemy, boss,
  prop, world, fx, ui, xmb). It has search, zoom ×1–×8, animated strips playing at the game's speed,
  overlays (cell grid, feet row 58 / centre column 32, gun anchors from `player_anchors.json`,
  wrap-around tiling preview 3 × 3 for textures), a palette panel, which layer won, and the check
  results as badges.
- **D15 Pixel editor.** Tools: pencil, eraser, line, rectangle, flood fill, colour picker, selection
  move, mirror X. It also has a palette (the image's colours + the project palette from
  `tools/pixgen/palette.py`), undo/redo, frame strip with onion skin, animation preview, and a grid.
  It never resizes a file and keeps the cell layout.
- **D16 `assets/hand/` wins.** Hand-painted files are saved under `assets/hand/<group>/<name>.png`.
  `tools/sprite_pack` collects `hand` before `fix` before `src`, so a re-run of the `tools/art`
  generators never overwrites hand work. The asset browser marks overridden files.

## 7. Enemy data

- **D17 One table.** `data/enemies.json` holds one record per `AiKind` (punk, gunslinger, drone,
  razor, swarm, boss) with the numbers that are now spread over the C code:
  - HP and poise;
  - move speed and reaction time;
  - XP and run budget cost;
  - drop chances;
  - the stats tied to each kind (e.g. gunslinger burst size and laser time, drone hover height).

  The first version holds exactly today's values. Generated C replaces the literals, and **all golden
  hashes and gate numbers stay unchanged**: that is the proof the move changed nothing.
- **D18 Schema-driven form.** `data/enemies.schema.json` uses a JSON-Schema subset: `type`
  (object/array/integer/number/string/boolean), `enum`, `minimum`, `maximum`, `description`, `title`,
  `properties`, `items`, `required`. The ENEMIES tab renders a form from it, shows the difference to
  the saved file, and saves.

## 8. Build tab

- **D19** Buttons for `make data` (and its validation report) and `make assets`, with the log shown.
  Afterwards: "rebuild the EBOOT (`make`) and copy `dist/PSP/GAME/CHROME/`".
- **D20 Tests.** Everything gets unit tests, red then green, logged in `docs/TEST_LOG.md`:
  - Python (`make test-tools`): formats, validators, codegen, server API on a temp repo copy.
  - JS (`make test-editor`): the pure `lib/` modules.
  - C (`make test`): every generated template is valid in the game and is actually picked, and the
    same seed gives the same map.
  - CI runs all three.

## 9. Proposals (ROOMS)

Rules the run room templates needed beyond D8–D10. They are built and tested (`tools/mapgen/rooms.py`,
`tests/test_room_templates.c`) and wait for approval like every proposal. All numbers are `#define`s
in `src/run/runmap.h`; `rooms.py` reads them from there, so C and Python cannot drift apart.

- **D21 Walls per type.** A `start` template needs door spots on `yneg`, an `exit` template on `ypos`,
  every other type on both walls (hard error). Fewer than 3 spots on a needed wall is a warning: the
  template then only fits rooms with that few doors there.
- **D22 How often.** `ROOM_TPL_PCT` = **45**: each room rolls once on a stream of its own (seed and room
  index); on a hit it takes a fitting template by `weight`. 45 % keeps the run varied (about 44 % of all
  rooms over 2000 seeds come from a template) and the gate unchanged within its bands. A templated room
  keeps its type, tier, waves and seed; only size, pillars, doors, dressing and spawn points change.
  With an empty table the map is byte for byte the old generator's (tested against a verbatim copy).
- **D23 Peaceful rooms have no pillars.** Shop and vendor templates stay free (R98), so the stand at
  (0, −30) and the way to it are never blocked.
- **D24 Doors.** At most `RUN_TPL_DOORS_MAX` = 5 spots per wall, at least 64 E apart (2 × door half + 16,
  the rule of `runmap_pillars…`/`run` tests). In front of every spot a lane stays free: no pillar within
  `RUN_TPL_LANE` = 72 E of that wall across the door width plus body and pillar (|x − door| < 52 E).
  Entry spots are the run start (0, hh − 40) and (door, ±(hh − 40)); a pillar keeps 28 E (pillar half +
  body) off each of them.
- **D25 The boss spot.** Exit templates keep (0, ±35 % of hh) `RUN_TPL_BOSS_CLEAR` = 24 E clear of
  pillars (the boss spawns there, R76).
- **D26 Spawn points.** At most 8; inside the walls by the 12 E body, not in a pillar, reachable, and at
  least `RUN_TPL_SPAWN_GAP` = 64 E from every entry spot. A wave fills them farthest from the player
  first (the Razor gets the farthest); more enemies than points stand in rings of 18 E around them.
  Spawn points in an exit template are unused (warning): the exit has the boss, no waves.
- **D27 Props.** At most 16; the sprite must be a packable, non-directional image under `assets/hand`,
  `assets/fix` or `assets/src` (a warning when it is not in a `prop/` folder); at most
  `RUN_TPL_PROP_OUT` = 64 E behind a wall. Warnings: a prop inside the arena (props do not collide), on
  the camera side (+x/+y), or behind a far door. A template with props replaces the generated street,
  lanterns and neon signs; the pillar crate stacks and the vendor's stand and figure stay
  (`prop_lantern` animates as before). A template without props keeps the generated dressing.
- **D28 Room for a vendor door.** The core graph is made before the vendor rooms (R96/R97) and must
  not change with them, so a core room's template must hold one more door on each wall that already
  has doors (a vendor may link there). Vendor rooms need one spot per wall.
- **D29 Which spots.** When a template offers more spots than the room needs, a seeded choice (from the
  room's seed) picks them; they are used left to right in the slot order of the rooms behind them, like
  the random rooms.
- **D30 Reachability.** 4-neighbour flood fill on the `RUN_TPL_GRID` = 8 E grid with a
  `RUN_TPL_BODY` = 12 E body from the run start entry; every free grid point and every entry spot must
  be reached. Other limits: name ≤ 31 characters, tiers 0..4 with min ≤ max, weight 1..100, fewer than
  255 templates (`RUN_TPL_NONE` = 0xFF).
- **D31 Engine limits.** `RUN_PILLARS_MAX` 2 → 8 (the random rooms still get 0–2, `RUN_PILLARS_GEN`),
  `DECOR_MAX` 40 → 64. In template rooms the test bot walks a breadth-first path on the same 8 E grid
  when the straight line is blocked, and always goes to the free spot in front of a door first.
  Tests swap the table with `runmap_set_templates(t, n)` (NULL = the generated one) and force the
  share with `runmap_set_template_pct(pct)` (−1 = `ROOM_TPL_PCT`).
