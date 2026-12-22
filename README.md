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
| `src/combat/` | combat rules, pure C (no PSP calls), unit-tested: actors, moves, parry, dash, poise, overdrive |
| `src/core/` | RAM log, arenas, memory budget, sleep save (from the ECHO project) |
| `src/main.c` | PSP entry point; build 1 = memory check + combat benchmark |
| `tests/` | unit tests, one file per module |

## Build 1 on the PSP

Shows the memory check and a combat benchmark (16 fighters, one minute of fights), and writes the
same to `log.txt` next to the EBOOT. The number that matters: the average and worst ms per frame.
