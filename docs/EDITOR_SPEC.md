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

## 13. Proposals (MAP UI)

Proposals from the map tabs (`tabs/rooms.js`, `tabs/infil.js`). They describe what the JS mirrors
(`lib/room_model.js`, `lib/infil_model.js`) do today where D10/D13 leave room; the Python validators
should match them, or the mirrors get adjusted.

- **D101 File text.** Map files are written as `json.dumps(doc, indent=2, ensure_ascii=False) + "\n"`
  with the keys in the order of D9 / D12 (nested: `doors` yneg, ypos; props sprite, x, y, h; guards
  kind, at, route; cams at, dir; objectives kind, at). Unknown keys are kept, after the known ones.
  Then load → save in the editor gives the identical file (tested), and diffs stay small.
- **D102 Room rule details.**
  - Entry spots: the run start `(0, hh - RUN_ENTRY_IN)` plus one `RUN_ENTRY_IN` inside each allowed
    door. A pillar "on the entry spot" overlaps a 24 × 24 E square (the body) around the run start.
  - "In front of a door": the pillar overlaps the lane door width × (`RUN_ENTRY_IN` + 12 E) from that
    wall.
  - Corner: `hw - (|pos| + RUN_DOOR_HALF) >= 2 * RUN_DOOR_HALF`.
  - Two allowed doors on one wall closer than 48 E are an error. A wall without allowed doors is a
    warning.
  - Reachability: body centres on the 8 E grid inside `hw - 12`, `hh - 12`, pillars grown by 12 E
    (box), BFS from the free point nearest the run start. Every free point must be reached.
  - Spawns outside the arena or in a pillar are errors. So are `tier_min..tier_max` outside 0..4 or
    reversed, and `weight` below 1 or not whole.
  - "Very open room above tier 2" means no pillar and `tier_max > 2`.
- **D103 Infil rule details.**
  - A level may list several missions. It must then hold each listed mission's main objectives
    exactly (codes 3 terminals + 1 vault, rescue 1 hostage, data 1 server). A main objective that no
    ticked mission uses is a warning. Proposal for the game: `st_generate` keeps only the main
    objectives of the mission it picked (plus keycard and cache). Otherwise a server in a codes
    floor would open the exit.
  - Exactly one keycard when there is a `D` tile, none otherwise. The keycard must be reachable
    without passing a `D` (error "behind its own locked door"). More than one cache is a warning.
  - A camera must be on a floor tile with a wall among its 4 neighbours. It is a warning when it
    looks straight into a wall.
  - The start must be on a passable tile. A patrol leg without a straight line of sight is a warning
    (the guard paths around it).
  - The editor's cones use the facing `st_begin` gives a guard (toward its first waypoint that is not
    its own tile). A camera is shown with its base cone and the ±40° sweep (S14).
- **D104 Generator exports.** `gen_<seed>_<level>` files are listed after the hand-made levels with a
  GEN badge. Missing fields get defaults: all levels, all missions, no guards/cams/objectives.
  Extra keys like `seed` are kept. "Dup" turns an export into a named level (`level_<seed>_<level>`).
- **D105 PSP preview.** The RUN ROOMS preview reproduces `gfx_camera` (yaw 45°, pitch 30°, zoom 1.45,
  sprites 1:1) at 480 × 272. It shows:
  - the floor `tex_floor_asphalt_b` at 64 texels per 44 E;
  - wall textures by the first room type (`draw_run_wall_texture`);
  - far walls 16 E and near walls 5 E with the neon strips;
  - pillars as the `decor.c` crate stack (without its seeded rotation) and props with the cell anchor
    lowered by a quarter of the cell width.

  The street dressing behind the walls is left out, because the game rolls it from the seed. Camera
  choices: "at entry" (where the run starts), "at centre", and "whole room".
- **D106 Asset fields the map tabs read.** From `/api/assets` they read `cell_w`, `cell_h` and, if
  present, `anchor: [x, y]`. Proposal: the server fills `anchor` from
  `tools.sprite_pack.spec.anchor_for`. Until then the tabs use (cell_w/2, cell_h-1), and (32, 58) for
  `npc_*`. `meta.props` names map to files by name, then name + `_s` (NPCs).
