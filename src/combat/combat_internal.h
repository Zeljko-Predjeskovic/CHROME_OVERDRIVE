/* Shared between the combat core's files (combat.c, status.c); not for other modules. */
#ifndef COMBAT_INTERNAL_H
#define COMBAT_INTERNAL_H
#include "combat/combat.h"

void cb_emit(Combat *c, CombatEventType t, int src, int dst, int amount);
void cb_kill_check(Combat *c, int att, int def);
void cb_cut_action(Actor *a);          /* back to idle at once (stun) */

/* status.c: called once per step for every living actor with time > 0, after the hits */
void cb_status_tick(Combat *c, int i);
/* summed percent modifiers of everything running on the actor (status.h) */
int  cb_status_move_pct(const Actor *a);
int  cb_status_taken_pct(const Actor *a);
int  cb_status_regen_pct(const Actor *a);

#endif
