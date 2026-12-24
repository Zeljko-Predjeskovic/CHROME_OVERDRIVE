/* The enemy kinds (COMBAT_SPEC 11). A header of its own, without dependencies, so the generated
 * enemy table (src/gen/enemies_gen.h, docs/EDITOR_SPEC.md D17) can be sized by it from combat.h. */
#ifndef AI_KIND_H
#define AI_KIND_H

/* AI_SWARM (B20, V65-V67): appended after AI_RAZOR so saved / tabled kinds keep their numbers;
 * AI_BOSS (B21, V69-V77): the gang leader, appended after AI_SWARM;
 * AI_ENFORCER (B24, V78-V84): the miniboss guarding the elite room, appended after AI_BOSS */
typedef enum { AI_NONE, AI_STREET_PUNK, AI_GUNSLINGER, AI_DRONE, AI_RAZOR, AI_SWARM, AI_BOSS, AI_ENFORCER } AiKind;
#define AI_KIND_COUNT (AI_ENFORCER + 1)   /* size of every table indexed by AiKind */

#endif
