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

## 12. Proposals (CORE)

- **D81 Asset paths.** `GET /api/assets` entries carry `path` with the layer first (`fix/player/x.png`,
  as in §5) and also `rel` (`player/x.png`, relative to `assets/<layer>/`), plus `sprite`, `dir`,
  `kind`, `layers` (every layer that has the file, winner first) and `anchor` (the spec anchor).
  `GET /assets/<layer>/<path>` accepts both forms, so `api.assetUrl(a.layer, a.rel)` and
  `api.assetUrl(a.layer, a.path)` both work.
- **D82 Only our own page.** The server refuses any request whose `Host` is not `127.0.0.1:<port>`,
  `localhost:<port>` or `[::1]:<port>`, and any request with an `Origin` from elsewhere (403), so a
  web page open in the same browser cannot write files or run `make` (DNS rebinding, cross-site POST).
- **D83 Hand files keep the size.** `PUT /api/hand/<group>/<name>.png` refuses a PNG whose size differs
  from `assets/fix/<group>/<name>.png` (D15: never resize). Paths are `<group>/<name>.png` with plain
  segments only; `.trash` and other dot folders cannot be written.
- **D84 Tab lifecycle.** Tabs are mounted once and stay mounted (unsaved work survives a switch).
  `mount(root, ctx, args)`; later `ctx.open(id, args)` calls the module's `open(args)`; `show()` /
  `hide()` are called on switches when present. `ctx.args` holds the latest args, `ctx.setDirty(bool)`
  marks the tab and asks before closing the page; leaving a dirty tab calls `beforeLeave()` (false or
  Promise<false> cancels). Keys 1–6 switch tabs except in ASSETS and PIXEL (Alt+1–6 there).
- **D85 Deleted maps go to `data/.trash/`** (git-ignored) instead of being removed, like hand files.
- **D86 Asset check levels.** Errors: wrong strip size / frame count against docs/ASSETS.md, reserved
  signal colours, unreadable files. Warnings: more than 15 colours in a T4 sprite (the build merges
  the rarest), colours outside the palette, semi-transparency, a texture seam ratio over 1.5, anchor
  frame count ≠ frames, a gun anchor outside the cell. `src/` images are not checked (the build
  converts them). Today the repo gives 0 errors and 131 warnings (124 "16 colours > 15", 6 texture seams, 1 gun anchor at y = 66 in `player_death_s` frame 5).
- **D87 `props` in `/api/meta`** lists every image name in the `prop` group of any layer, which
  includes `neon_sign_*` and the `npc_*_s` figures; the rooms validator may want to narrow it to
  `prop_*` / `neon_sign_*`.
## 14. Proposals (ASSET UI)

Waiting for approval; the ASSETS and PIXEL tabs already work this way.

- **D121 Passing `open()` arguments.** The PIXEL tab reads them from `mount(root, ctx, args)` or
  from `ctx.args`, and it also has `tab.open(args)` for when it is already mounted. The shell should
  use one of these (`args = { path, layer, asset? }`; `asset` is the `/api/assets` record and saves a
  second request).
- **D122 Edits survive a tab switch.** The PIXEL tab keeps the open image, history and colours at
  module level, so switching to another tab and back loses nothing. A page-level `beforeunload`
  warns while edits are unsaved. `tab.dirty` and `tab.beforeLeave()` are there if the shell wants
  to ask before switching.
- **D123 Preview timing.** Strips play at 60 ticks per second with the rates in `src/game/anim.c`
  (idle 8, run/walk 5, miniboss/boss walk 6, drone fly/low 4, aim 10, hack 8, od 6; hold: guard 3,
  parry 5, death 6, boss phase 8). Attacks, hits and dashes are spread over the move's length in the
  game, so the preview uses 4 ticks per frame and marks it "(est.)"; fx use 3, other images 8. If
  anim.c changes, `lib/strip.js` must follow (`strip.test.mjs` pins the numbers).
- **D124 `anchors` shape.** The browser draws gun anchors from `anchors` in `/api/assets` as the
  per-frame list of `player_anchors.json` for the file's direction (`[{L, R, gun}, …]`); `weapon_*`
  files show the grip at 16,8. The server should send exactly that list.
- **D125 Painting rules.** Every tool is clipped to the current frame (no paint bleeds into the next
  cell). Flood fill is 4-neighbour, contiguous, tolerance 0 by default (largest channel difference);
  all alpha-0 pixels count as one colour. Moving a selection keeps the pixels under its transparent
  parts. "Dup → next" copies the frame onto the next cell, because the frame count is fixed (D15).
- **D126 Half-transparent pixels.** The browser canvas premultiplies alpha, so pixels with alpha
  between 1 and 254 can shift by one step on load and save. The game art uses only alpha 0 and 255;
  a check for half-transparent pixels in `/api/assets/check` would catch the rest.
## 11. Proposals (ENEMIES)

What `data/enemies.json` holds today is listed in its schema. These numbers were seen in the C code and
**not** moved; each waits for a decision.

- **D61 Movesets as data.** The frame data (startup, active, recovery, damage, poise, range, arc, …) of
  `g_punk_knife`, `g_katana` (shared by the player and Razor) and the three boss movesets stay in
  `src/combat/movesets.c`. They are combat rules shared with the player (COMBAT_SPEC 4.1), so they belong
  in their own table and tab (`data/movesets.json`), not as fields of one enemy.
- **D62 Whole gun rows.** Only laser, burst, burst gap and damage moved (`<kind>.gun`). Startup,
  recovery, poise, bullet speed, range, radius, magazine, reload, assist, knock, pellets and spread stay
  in `movesets.c`. Proposal: `data/guns.json` for every GunDef, player guns included. The swarm has no gun
  group because it fires the guard drone's gun (`g_drone_gun`); a gun of its own would be a new mechanic.
- **D63 Global AI rules.** `AI_THINK` (10 frames, the same for all kinds), `SEPARATION` (22 E),
  `AI_GUN_TOKENS` (2), `AI_MELEE_TOKENS` / `g_tune.melee_tokens` (2) and `AI_HISTORY` are COMBAT_SPEC 10
  rules for everybody, not per kind. They could become one `rules` record later.
- **D64 Numbers inside the behaviour.** Circling and backing speeds (0.4–0.8 of the stick), the punk's
  dash back (a coin flip), Razor's chain length (2 or 3), Razor's start overdrive (100) and the overdrive
  minimum of 30 (rule 8.2, the player's too), the Gunslinger's hack set: these shape the behaviour; as
  data they would only be useful with a designer asking for them.
- **D65 Swarm spread.** `CB_SWARM_SPREAD` (32 E) is the proven bound of the dance formula in
  `combat_swarm_offset` (22 + 4 + 1.5 + 3√2), not a knob: changing it changes nothing on screen. The
  formula's own constants could become data if the swarm's look should be tunable. The swarm's
  `move_pct` must equal the drone's (V68, `tests/test_feedback.c`); the validator warns.
- **D66 Spawn rules.** Who comes when (wave mode: Gunslingers from wave 2, drones from 4, Razor every
  third wave from 6, `SWARM_WAVE_FROM` 8; runs: `runmap_wave_drones`, tier HP; Infiltration guard mix)
  belongs to the room and wave data, not to the enemy record.
- **D67 Boss presentation and sizes.** `BOSS_NAME`, the phase banners, `BOSS_INTRO` (90),
  `BOSS_ADDS_MAX` (4, an array size) and `BOSS_PHASES` (3, an array size, checked equal to
  `ENEMY_BOSS_PHASES` and `AI_BOSS_STAGES`) stay in C. The display names in the JSON are for the editor
  only; the HUD could read them later (it writes names in capitals).
- **D68 Boss rewards.** The boss has no `rewards` / `drop` group: its brain is cleared before the kill is
  counted (open point R80), so XP, budget cost and drop are 0. When R80 is decided, add the groups to the
  boss's schema and stop clearing the brain in `boss.c`.
- **D69 Player record.** `PLAYER_HP`, `PLAYER_POISE`, `PLAYER_STAGGER`, `PLAYER_RAM` (`game.c`) could be
  a `player` record in the same file, with the same proof (golden hashes, gate).
- **D70 One way to read.** Static initializers (GunDefs, `g_tune`, `g_boss_phase`) cannot read
  `g_enemy`, so `enemies_gen.h` also writes the body, gun and phase values as `ENEMY_<KIND>_<GROUP>_<FIELD>`
  / `ENEMY_BOSS_PHASE<k>_<FIELD>` constants. Both come from the same JSON. Generating the GunDefs and
  `g_boss_phase` whole (with D61/D62) would remove the constants.
- **D71 Punk reaction.** The punk's `body.react` (20) is the start value of the debug menu's PUNK REACTION
  (`g_tune.punk_react`), which the AI reads live; the other kinds read the table.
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
