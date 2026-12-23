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

## 10. Proposals (INFIL)

Made concrete while building the INFIL part (`tools/mapgen/infil.py`, `st_generate`). They wait for
approval; D41–D43 and D45–D46 are already implemented this way, D44 only as warnings.

- **D41 How a template is picked (D11 made concrete).** The floor's mission stays the maze's own
  first draw (`st_mission_of(seed, level)`), so missions per seed are unchanged. A separate hash of
  the seed and level then decides: in `ST_TPL_PCT` % of the floors that have a fitting template
  (`levels` ∋ level and `missions` ∋ mission) one is used, chosen by `weight`. The maze's random
  stream is never touched: with an empty table every floor is byte for byte the old maze (C test with
  a hash recorded before the change). `st_generate_maze` is the maze alone (export tool, maze tests).
- **D42 `ST_TPL_PCT` = 50** (`src/stealth/stealth.h`). With few templates the same hand-drawn floor
  comes back often, so not higher; raise it as the collection grows.
- **D43 One template, several missions.** A template lists the objectives of every mission it
  names; `st_tpl_fill` keeps the floor's main objectives (codes: terminals + vault, rescue: hostage,
  data: server) plus keycard and cache. The counts mirror `st_generate`: codes 3 terminals + 1 vault,
  rescue 1 hostage, data 1 server, always 1 cache, a keycard exactly when there is a `D` tile.
  Objectives, guards and cameras must stand on floor (`.` or `,`). Bad `format`, `name`, `levels`,
  `missions`, `weight`, guard or objective kinds are hard errors too.
- **D44 Warnings now, errors later?** The generator's own safety rules are checked as warnings: a
  patrol within 150 E with sight of the start, a camera seeing the start (±65°, 150 E), the keycard
  behind its own door, objectives closer than 40 E to each other / 64 E to the start / 32 E to the
  exit, the start in the dark, a camera looking into its own wall, a route not starting at the guard,
  a guard without a route, an objective kind no listed mission uses. Proposal: the first three become
  hard errors (they make a floor unfair or unsolvable). The C test already requires all of them for
  the committed templates and lets a bot win every template.
- **D45 Spawns in E.** Tile centres like `st_tile_center`. A camera hangs on the neighbouring wall
  most behind its view (ties in the order facing +x, +y, −x, −y), 2 E in front of the wall face and
  centred on the tile along it, like `make_cam`; `base` = `dir` as `atan2` gives it. A guard spawns at
  `at` and walks `route` as a loop (starting toward `route[1]`, like the generator's patrols); an
  empty route = it stands on `at`.
- **D46 Export.** `make infil-export SEEDS="seed:level …"` (host cc, `tools/infil_export.c`) writes
  the maze `st_generate_maze` builds as format-1 JSON to `data/maps/infil/gen_<seed>_<level>.json`
  (positions back to tiles, camera `dir` in whole degrees). Exports are templates like any other once
  committed; delete or edit them in the editor.
