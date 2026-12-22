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
/* B16: a status applied after this step's hits (a hack landing) starts counting in the next step,
 * exactly like the hack timers it replaced */
int  cb_apply_status_late(Combat *c, int i, StatusId id, int src);

/* B16 (rules.c): hits that are not a moveset's attack, resolved with the melee hits of the step */
typedef enum { HK_MELEE, HK_TRAIL, HK_WAVE } HitKind;
typedef struct { int att, def, kind; } CbHit;
#define CB_MAX_HITS (CB_MAX_ACTORS * 4)
int  cb_armor(const Actor *a);                          /* armor + armor_bonus, at least 0 (5.3) */
int  cb_dodged(Combat *c, int att, int def);            /* dash i-frames (4.2): 1 = dodged, events and OD done */
int  cb_weak_dir(const Combat *c, int att, int def, float fx, float fy);   /* V53; (fx, fy) points from def to the hit's origin */
void cb_trail_start(Actor *a);                          /* a dash starts (V50) */
void cb_trail_hits(Combat *c, int i, CbHit *hits, int *n);
void cb_wave_hits(Combat *c, int i, CbHit *hits, int *n);   /* a heavy reaches its first active frame (V52) */
void cb_resolve_area(Combat *c, CbHit h);
void cb_reflect(Combat *c, Projectile *p, int j);       /* V51: j parried p */
void cb_parry_heal(Combat *c, int j);                   /* perfect parry with AMF_PARRY_HEAL */

#endif
