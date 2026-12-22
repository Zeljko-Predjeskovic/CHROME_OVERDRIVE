/* The one bridge from the run's progression (PlayerMods) to the combat Actor.
 * The game calls progress_apply_mods() after every level-up pick, implant change and run start.
 * Owned by the combat-rules work: new PlayerMods fields get their mapping here. */
#ifndef PROGRESS_APPLY_H
#define PROGRESS_APPLY_H
#include "combat/combat.h"
#include "progress/progress.h"

void progress_apply_mods(const PlayerMods *pm, Actor *a);

#endif
