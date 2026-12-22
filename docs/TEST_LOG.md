# Test log

Every implementation gets unit tests (`make test`, runs on the Mac/PC, no PSP needed). Each test is
seen **red** against a stub or a deliberately broken rule before it is seen **green**.
Emulator runs only answer "does it boot"; numbers come from the PSP.

| Date | Build | What | Tests | Red | Green / notes |
|---|---|---|---|---|---|
| 2026-12-22 | B1 | Combat core (`src/combat/`), COMBAT_SPEC 1.1 scenarios 1-10, 12-14, 16, 17 + walking, dash charges, guard whiff, overdrive energy, poise regen | 25 tests in `tests/test_combat.c` | against an empty stub: 20 of 23 tests (54 checks) failed. 3 passed against the stub because it never changes state (stagger ends with full poise, overdrive needs 30, determinism); they guard against regressions. Mutations: perfect parry window 5 -> edge test red; parry window 11 -> 2 tests red; perfect dodge to 7 -> red; i-frames from 1 -> red; player 0.25 in enemy overdrive -> F1 test red; hits resolved one at a time -> trade test red. The first mutation passed at first: the edge tests were missing and were added. | 152 of 152 checks pass. One real bug found by the poise-regen test: the hit frame counted as quiet time. |
| 2026-12-22 | B1 | Core modules taken over from ECHO (log, arena, budget, sleep save) | 22 tests copied with them | seen red in the ECHO project | pass |
| 2026-12-22 | B1 | PSP boot: memory budget (heap probe), combat benchmark | - | - | PPSSPP: boots, heap 52 MB (64 MB mode), benchmark hash identical over two runs. PSP-3000 timing still to measure. |
