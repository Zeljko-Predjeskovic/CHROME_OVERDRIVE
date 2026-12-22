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

## Test in PPSSPP

```bash
make clean && make AUTOTEST=1
scripts/ppsspp_autotest.sh
```

Plays a script (walk, lock-on, parry, Overdrive, finisher, waves, pause, death, restart), writes
yes/no checks to `shots/autotest.log` and frames to `shots/*.bmp`. Build the normal EBOOT again
(`make clean && make`) before copying to the PSP.
