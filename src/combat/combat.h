/* CHROME//OVERDRIVE combat core (docs/COMBAT_SPEC.md).
 *
 * Pure C, no PSP calls: unit-tested on the PC. One system for everybody: the player and every
 * enemy are Actors; input or AI only writes an Intent, the rules below decide what happens.
 * The step runs at a fixed 60 Hz. Every actor has its own time factor (Overdrive, hitstop),
 * kept in fixed point (1/256 frame) so results are exact and replays are deterministic. */
#ifndef COMBAT_COMBAT_H
#define COMBAT_COMBAT_H
#include <stdint.h>
#include "combat/status.h"
#include "gen/enemies_gen.h"   /* g_enemy: enemy numbers from data/enemies.json (EDITOR_SPEC D17) */

#define FX_ONE 256                 /* one frame in fixed point */
#define FX(f) ((int32_t)((f) * FX_ONE))
#define CB_MAX_ACTORS 16
#define CB_MAX_EVENTS 64
#define CB_MAX_PROJ 48              /* a shotgun blast is several projectiles */
#define CB_BUFFER_FRAMES 8
#define CB_BODY_RADIUS 8.0f   /* bodies keep 16 E apart; a dash passes through (prototype rule) */         /* spec 3.2: a press waits this many frames */

/* ---- intents: what an actor wants this frame (pressed = new this frame) */
enum {
    IN_LIGHT = 1 << 0, IN_HEAVY = 1 << 1, IN_DASH = 1 << 2, IN_GUARD = 1 << 3,
    IN_SHOOT = 1 << 4, IN_OVERDRIVE = 1 << 5, IN_HACK = 1 << 6, IN_SWITCH = 1 << 7,
    IN_CYBER = 1 << 8,          /* cyberware 1, D-pad left (3.1; B16: arm blade lunge) */
};
#define CB_INTENT_BITS 9
/* hack: which quickhack an IN_HACK press uploads (HackId, 0 = HACK_WEAPON_BLOCK);
 * hack_at: target actor + 1, 0 = the lock-on target (spec 6). The AI has no lock and names it. */
typedef struct { uint16_t pressed, held; float mx, my; uint8_t hack; int8_t hack_at; } Intent;

/* ---- quickhacks (spec 6, 7): src/combat/hack.c. Same rules for the player and every enemy. */
/* HACK_CAM_LOOP / HACK_SHUTDOWN (Infiltration, STEALTH_SPEC S15) work only on cameras (Actor.camera),
 * and a camera takes no other hack; the game applies their effect on EV_HACK_DONE */
typedef enum { HACK_NONE, HACK_WEAPON_BLOCK, HACK_SHORT_CIRCUIT, HACK_OD_BREAK, HACK_OPTICS,
               HACK_CAM_LOOP, HACK_SHUTDOWN, HACK_COUNT } HackId;
typedef struct { const char *name; int ram, upload; } HackDef;   /* upload in the hacker's own frames */
extern const HackDef g_hacks[HACK_COUNT];
#define HACK_BIT(h) (1u << (h))
/* EV_HACK_FAIL amount: why nothing started */
enum { HACK_FAIL_NO_TARGET = 1, HACK_FAIL_NO_RAM, HACK_FAIL_BUSY, HACK_FAIL_UNKNOWN };

/* ---- actions */
typedef enum {
    ACT_IDLE, ACT_LIGHT1, ACT_LIGHT2, ACT_LIGHT3, ACT_HEAVY, ACT_HEAVY_COMBO, ACT_DASH_ATTACK,
    ACT_DASH, ACT_GUARD, ACT_GUARD_WHIFF, ACT_STAGGER, ACT_RECOIL, ACT_FINISHER, ACT_SHOOT,
    ACT_SWITCH,                          /* weapon switch (4.6) */
    ACT_ARM_BLADE,                       /* B16: cyberware arm blade lunge; data g_arm_blade, not the moveset */
    ACT_COUNT
} ActionId;

/* AF_LUNGE (B21 boss, V70): the step happens over the active frames only, not over the startup:
 * the wind-up stands still (a readable telegraph), then the attack covers the ground fast */
enum { AF_UNPARRYABLE = 1, AF_SUPERARMOR = 2, AF_LUNGE = 4 };

typedef struct {
    int16_t startup, active, recovery;   /* frames */
    int16_t damage, poise;               /* poise damage */
    int16_t hitstop;                     /* frames, both attacker and target */
    float step;                          /* forward movement over startup + active, E */
    float range, arc;                    /* reach in E, cone in degrees */
    uint8_t flags;
    int16_t cancel;                      /* first recovery frame that Dash/Guard may cancel (0 = none) */
    float knock;                         /* knockback of the target, E */
} ActionDef;

/* a moveset is the data that makes a fighter: the same rules read different tables */
typedef struct {
    ActionDef act[ACT_COUNT];
    int16_t combo_open;     /* frames of recovery during which the next light continues the combo */
    int16_t light_cancel;   /* recovery frame from which the next light may start */
    /* heavy charge (4.1; B12): hold the heavy at its last startup frame for up to charge_max own frames.
     * 0 = this moveset cannot charge. charge_levels 0 = damage grows smoothly (katana);
     * n = in n steps of charge_max / n frames (mono hammer, V36). At full charge the heavy does
     * charge_dmg / charge_poise; charge_range / charge_arc > 0 also widen its hitbox (360 = all around). */
    int16_t charge_max, charge_levels;
    int16_t charge_dmg, charge_poise;
    float charge_range, charge_arc;
} Moveset;
#define SWITCH_FRAMES 8     /* 4.6: a weapon switch takes 8 own frames */

/* a gun (4.4): separate from the moveset, on circle; anybody can carry one */
typedef struct {
    int16_t startup, recovery;          /* the shot leaves on frame startup + 1; next shot after both */
    int16_t damage, poise, crit_pct;    /* crit x1.5 */
    float speed, range, radius;         /* projectile, E per world frame */
    int16_t mag, reload, idle_reload;   /* rounds; frames to reload; frames without a shot until it reloads */
    float assist;                       /* degrees of aim help without lock-on */
    int16_t weave;                      /* frames the light chain stays open after a woven shot */
    float knock;
    int16_t aim;                        /* frames of laser line before the startup (spec 9), 0 = none */
    int16_t burst, gap;                 /* shots per trigger (0 = 1) and frames between them */
    int16_t pellets;                    /* projectiles per shot (0 = 1), fanned evenly over `spread` (B12, V38) */
    float spread;                       /* degrees between the outermost pellets */
} GunDef;
extern const GunDef g_pistol;
extern const GunDef g_jackal_pistol;    /* Gunslinger (spec 11) */
extern const GunDef g_drone_gun;        /* guard drone (spec 11) */
extern const GunDef g_shotgun;          /* B12, V38: pellets, close range, high poise */
extern const GunDef g_boss_cannon;      /* B21 boss arm cannon (V73): laser, 3 bursts of a 3-bullet fan */

extern const Moveset g_katana;      /* player and Razor (spec 4.1) */
extern const Moveset g_punk_knife;  /* Street Punk (spec 11) */
extern const Moveset g_mono_hammer; /* B12, V35-V37: slow, super armor, charge levels, 360 slam */
extern const ActionDef g_arm_blade; /* B16, V55: the Scythe arm lunge, the same for every carrier */
/* B21 gang leader boss (V69-V77): one moveset per phase */
extern const Moveset g_boss_p1;     /* coat: cleaver chain, shoulder charge */
extern const Moveset g_boss_p2;     /* coat off: shorter chain, jump slam (shock ring) */
extern const Moveset g_boss_p3;     /* overdrive: fast chain, charge, spin slam from the chain */
extern const Moveset g_enforcer;     /* B24 miniboss (V79): white 2-hit combo, red charge, red ground slam from the combo */

/* ---- stat modifiers (B12, V44): the one place upgrades and cyberware change an actor's numbers.
 * Every field is a percent or a flat bonus ADDED to the base; all zero (what combat_add sets) means
 * the rules run exactly as without modifiers. Write them with combat_set_mods() (it applies
 * max_hp_bonus); the other fields are read live by the rules:
 *   damage_pct      outgoing damage of melee hits and bullets, +% (before stagger bonus and armor)
 *   poise_dmg_pct   outgoing poise damage of melee hits and bullets, +%
 *   move_pct        walk and dash distance, +% (adds to status move_pct; the sum is at least -100)
 *   max_hp_bonus    added to hp_max (and to hp when it grows)
 *   ram_max_bonus   added to the RAM maximum; read by the RAM owner (quickhack module), not by combat.c
 *   od_gain_pct     Overdrive gains from parry, dodge, kill and finisher, +% (not the passive regen)
 *   crit_pct_bonus  crit chance in percent points, added to the gun's; melee hits crit only with it */
/* B16 (V46-V60): the rest of the upgrade and cyberware rules, again all zero = spec values:
 *   od_drain_pct    Overdrive drain per second, +%
 *   od_world_fx     world time factor (fixed, FX_ONE = 1.0) while THIS actor is in Overdrive;
 *                   0 = spec 8.1's 0.25. With several actors in Overdrive the slowest world wins (V47)
 *   ram_regen_pct   RAM regeneration speed, +% (+50 = 1 RAM per 80 instead of 120 frames)
 *   armor_bonus     added to `armor` in the damage formula 5.3
 *   mag_bonus       rounds added to the pistol's magazine; other guns pro rata (V48)
 *   dash_bonus      dash charges on top of 2 (4.2)
 *   parry_bonus     frames added to both parry windows (4.3: perfect 1..4+n, parry ..10+n)
 *   parry_heal      HP a perfect parry heals with AMF_PARRY_HEAL (0 = CB_PARRY_HEAL)
 *   finisher_ram    RAM on top of 5.5's +2
 *   od_kill_bonus   Overdrive energy on top of 8.2's +10 for a kill while in Overdrive
 *   trail_dmg       AMF_SHOCK_TRAIL damage (0 = CB_TRAIL_DMG)
 *   flags           AMF_* rules this actor has */
enum {
    AMF_PARRY_HEAL     = 1u << 0,   /* perfect parry heals */
    AMF_SHOCK_TRAIL    = 1u << 1,   /* dash leaves a damaging trail (V50) */
    AMF_BULLET_REFLECT = 1u << 2,   /* parried projectiles fly back at the shooter (V51) */
    AMF_HEAVY_WAVE     = 1u << 3,   /* a fully charged heavy sends a shock wave (V52) */
    AMF_WEAKSPOTS      = 1u << 4,   /* hits on weak spots always crit (V53) */
    AMF_ARM_BLADE      = 1u << 5,   /* IN_CYBER: arm blade lunge (V55) */
};
#define CB_PARRY_HEAL 5
#define CB_TRAIL_DMG  8
typedef struct {
    int16_t damage_pct, poise_dmg_pct, move_pct;
    int16_t max_hp_bonus, ram_max_bonus;
    int16_t od_gain_pct, crit_pct_bonus;
    int16_t od_drain_pct, od_world_fx, ram_regen_pct;
    int16_t armor_bonus, mag_bonus, dash_bonus, parry_bonus;
    int16_t parry_heal, finisher_ram, od_kill_bonus, trail_dmg;
    uint16_t flags;
} ActorMods;

/* ---- actors */
typedef struct {
    int alive, team, is_player, elite;
    float x, y, face_x, face_y;
    int hp, hp_max;
    int32_t poise, poise_max;            /* fixed point */
    int32_t poise_idle;                  /* fixed: actor time since last poise damage */
    int stagger_frames;                  /* 60 enemies, 30 player */
    int armor;

    int32_t od, od_cooldown;             /* overdrive energy (fixed, max 100*FX_ONE) and cooldown */
    int od_active;
    int32_t od_invuln;                   /* fixed: activation frames left (invulnerable) */
    int32_t od_frac;                     /* sixtieths of a fixed unit not yet added or drained */
    int ram, ram_max;                    /* quickhack memory (5.1, 6) */
    int32_t ram_regen;                   /* fixed: own time toward the next RAM point */
    unsigned hacks;                      /* HACK_BIT of every hack it knows */
    int machine;                         /* drones, turrets: Short Circuit hits twice as hard */
    int camera;                          /* Infiltration wall camera: only camera hacks reach it (S15) */
    HackId hack;                         /* upload running, HACK_NONE = none */
    int hack_target, hack_paid;
    int32_t hack_t, hack_blind;          /* fixed: own time uploading / target out of sight */
    uint8_t hack_req, hack_req_at;       /* from the last IN_HACK press (Intent.hack, hack_at) */
    /* B16: the hack effects are statuses now (ST_WEAPON_BLOCKED, ST_OD_BLOCKED, ST_OPTICS_JAMMED) */

    const Moveset *moves;                /* the active melee weapon: melee[melee_slot] */
    const Moveset *melee[2];             /* 4.6: two melee slots, slot 1 may be empty */
    int melee_slot;
    ActorMods mods;                      /* neutral = all zero */
    ActiveStatus st[CB_MAX_STATUS];      /* running statuses (status.h) */
    ActionId act;
    int32_t t;                           /* fixed: actor frames into the action */
    int frame;                           /* action frame evaluated in the last step (1 = first) */
    int32_t charge;                      /* fixed: heavy attack charge, 0..40 frames */
    int32_t act_len;                     /* fixed: total length (stagger, whiff, finisher) */
    uint32_t hit_mask;                   /* actors already hit by this action */
    int combo;                           /* 0..2: last light of the chain */
    int32_t combo_left;                  /* fixed: chain still open after the action ended */
    int guard_parry_used;
    int dash_charges;
    int32_t dash_recharge;
    int dash_perfect;                    /* perfect dodge already counted this dash */
    float trail_x0, trail_y0, trail_x1, trail_y1;   /* B16 shock trail: the last dash's path (V50) */
    int32_t trail_left;                  /* fixed own frames the trail still burns, 0 = none */
    uint32_t trail_hit;                  /* actors this trail already hit */
    int32_t wave_left;                   /* fixed own frames of the shock wave ring (drawing only, V52) */
    float wave_x, wave_y;
    int32_t cyber_cd;                    /* fixed own frames until the arm blade is ready again (V55) */
    int finisher_target;

    int lock;                    /* lock-on target, -1 = none (4.5) */
    const GunDef *gun;                   /* NULL: cannot shoot */
    int ammo;
    int32_t reload;                      /* fixed: frames left, 0 = ready */
    int32_t since_shot;                  /* fixed: actor time since the last shot (idle reload) */
    int trigger;                         /* V64: IN_SHOOT held since its press: the next shot starts by itself */
    ActionId weave_next;                 /* light that continues the chain after a woven shot */
    int32_t weave_left;                  /* fixed */
    int aim_target;                      /* who the laser follows, -1 = straight on */
    int hover;                           /* drone (spec 11): melee passes under it unless it flies low */
    float hurt;                          /* extra hurtbox radius, E, for blades, bullets and ground effects (V61); 0 = body only */
    int hp_floor;                        /* B21 boss (V71): no damage takes hp below this (0 = off): a phase cannot be skipped */
    int hack_resist;                     /* B21 boss (V75): percent less effect of every quickhack on it (0 = full effect) */
    int finisher_pct;                    /* B21 boss (V71): a finisher takes this percent of hp_max (0 = rule 5.5: 40, elite 20) */
    int32_t low_left;                    /* fixed: own frames it still flies low after its shot */
    int parry_stagger;                   /* parried bullets that stagger it (drone: 2), 0 = never */
    int parry_count;
    int32_t hitstop;                     /* real frames left, fixed */
    int32_t time;                        /* this frame's time factor, fixed (spec 8.1) */
    uint8_t buf_age[CB_INTENT_BITS];     /* per intent bit: frames since press, 0 = none */
    uint16_t held;
    float mx, my;
} Actor;

/* ---- events: everything presentation, audio and tests need to know */
/* Values the PSP debug menu can change while playing (ROADMAP 1a). Defaults are the spec's
 * start values; combat_tuning_reset() restores them. Everything else stays a constant. */
typedef struct {
    int perfect_parry_end;    /* guard frames 1..n are a perfect parry (4.3): 4 */
    int parry_end;            /* .. up to this frame a parry: 10 */
    int dash_iframe_first;    /* (4.2): 2 */
    int dash_iframe_last;     /* 10 */
    int dash_perfect_last;    /* 6 */
    int hitstop_pct;          /* all hitstops scaled: 100 */
    int walk_x10;             /* walk speed in tenths of E per frame: 18 */
    int od_drain;             /* Overdrive drain per second (8.2): 40 */
    int punk_react;           /* Street Punk reaction time in frames (11): 20 */
    int melee_tokens;         /* enemies attacking at once (10): 2 */
} CombatTuning;
extern CombatTuning g_tune;
void combat_tuning_reset(void);

typedef enum {
    EV_HIT, EV_BLOCK, EV_PARRY, EV_PERFECT_PARRY, EV_DODGE, EV_PERFECT_DODGE, EV_STAGGER,
    EV_INTERRUPT, EV_FINISHER, EV_DEATH, EV_OVERDRIVE_ON, EV_OVERDRIVE_OFF, EV_GUARD_BREAK,
    EV_SHOT, EV_RELOAD,
    EV_HACK_START, EV_HACK_DONE, EV_HACK_ABORT, EV_HACK_FAIL,   /* src hacker, dst target; amount: hack / hack / RAM back / reason */
    EV_SWITCH,        /* src switched weapons, amount = new slot */
    EV_STATUS_ON,     /* src applied status `amount` to dst */
    EV_STATUS_OFF,    /* status `amount` on dst ran out */
    EV_STATUS_DMG,    /* DoT: dst lost `amount` HP, src = who applied it */
    EV_HEAL,          /* B16: dst healed `amount` HP (perfect parry with AMF_PARRY_HEAL) */
    EV_COUNT
} CombatEventType;
typedef struct { CombatEventType type; int src, dst, amount; } CombatEvent;

typedef struct {
    int alive, owner, team;
    float x, y, dx, dy;                  /* position, unit direction */
    float left;                          /* range left, E */
    const GunDef *gun;
    uint32_t passed;                     /* actors it already went through (dodged, invulnerable) */
    int reflected;                       /* B16: parried back (AMF_BULLET_REFLECT); drawing tints it */
} Projectile;

typedef struct {
    Actor a[CB_MAX_ACTORS];
    int n;
    uint32_t frame;
    int32_t world_time;                  /* fixed */
    CombatEvent ev[CB_MAX_EVENTS];       /* this step's events (for effects and sound) */
    int nev;
    int ev_total[EV_COUNT];              /* all events since combat_init, per type (sized by the enum) */
    Projectile p[CB_MAX_PROJ];
    uint32_t rng;                        /* crits; deterministic */
} Combat;

void combat_init(Combat *c);
/* adds an actor at (x, y) facing right; returns its index */
int  combat_add(Combat *c, const Moveset *m, int team, int hp, int poise, float x, float y);
void combat_step(Combat *c, const Intent *in);     /* in[i] for actor i */
int  combat_count(const Combat *c, CombatEventType t);   /* events of a type since combat_init */
int  combat_phase(const Actor *a);
void combat_give_gun(Combat *c, int i, const GunDef *gun);   /* full magazine */
int  combat_projectiles(const Combat *c);          /* alive projectiles */                 /* 0 startup, 1 active, 2 recovery, -1 not an attack */
/* a shot's laser line (spec 9): aiming, and frozen in its last frames (V12) */
int combat_aiming(const Actor *a);
int combat_aim_locked(const Actor *a);
int combat_flies_high(const Actor *a);  /* a hovering drone out of melee reach */
/* V61-V63 (user playtest 2026-12-23): the guard drone is fairer. A bigger hurtbox, slower legs,
 * low during its whole shot, and heavies reach up to it even when it hovers high. */
#define CB_DRONE_HURT     (g_enemy[AI_DRONE].drone.hurt)       /* E added to every reach against it: 10 (data/enemies.json) */
#define CB_DRONE_MOVE_PCT (g_enemy[AI_DRONE].drone.move_pct)   /* -40: walks 1.08 instead of 1.8 E per frame (data/enemies.json) */
void combat_make_drone(Actor *a);   /* hover, 2 parries, machine, hurtbox and legs of the guard drone */
/* V65-V67 (user playtest 2026-12-23): the drone swarm is ONE actor with one big shared hurtbox,
 * drawn as up to 5 small drones around its centre; fewer drones are drawn as its HP falls */
/* data/enemies.json, swarm.swarm: */
#define CB_SWARM_HURT     (g_enemy[AI_SWARM].swarm.hurt)       /* E added to every reach against it: 30; V68: was 20, the drones now spread to 32 E */
#define CB_SWARM_MOVE_PCT (g_enemy[AI_SWARM].swarm.move_pct)   /* V68: walks like a drone, -40 = 1.08 E per frame (was -50) */
#define CB_SWARM_DRONES   (g_enemy[AI_SWARM].swarm.drones)     /* drones drawn at full HP: 5 */
#define CB_SWARM_PARRIES  (g_enemy[AI_SWARM].swarm.parries)    /* parried bullets that stagger it: 3 */
void combat_make_swarm(Actor *a);   /* low (no hover), machine, 3 parries, hurtbox and legs of the swarm */
int  combat_swarm_drones(const Actor *a);
/* V68: offset of drone k of n from the swarm's centre at frame t (seed: each swarm its own dance) */
#define CB_SWARM_SPREAD   32.0f     /* E: no drone flies further from the centre */
void combat_swarm_offset(int k, int n, uint32_t t, uint32_t seed, float *dx, float *dy, float *dh);   /* drones to draw: 0 dead, else 1..CB_SWARM_DRONES by HP */
int combat_gun_frames(const GunDef *g); /* one trigger pull, laser to end of recovery */
/* R: lock the nearest enemy (4.5) or release the lock; returns the target or -1 */
int combat_lock(Combat *c, int i);
uint32_t combat_hash(const Combat *c);

/* quickhacks (hack.c) */
int  hack_progress_pct(const Actor *a);                 /* running upload 0..100, -1 = none */
/* combat_step's hooks: the press (step 1) and the uploads after all hits of the step (spec 2.8) */
void hack_intent(Actor *a, const Intent *in);
void hack_update(Combat *c, const int32_t *poise_before);
/* combat.c rules that hack.c shares (one system for everybody) */
void cb_emit(Combat *c, CombatEventType t, int src, int dst, int amount);
void cb_stagger(Combat *c, int i, int frames);
void cb_idle(Actor *a);
void cb_freeze(Actor *a, int frames);
void cb_kill_check(Combat *c, int att, int def);
/* ---- weapons (4.6; B12). Equipping never needs a step; a merchant or loot calls these. */
void combat_equip_melee(Actor *a, int slot, const Moveset *m);  /* slot 0/1; NULL empties slot 1 */
void combat_equip_gun(Actor *a, const GunDef *g);               /* full magazine; NULL = no gun */
int  combat_charge_level(const Actor *a);   /* heavy charge: level 0..charge_levels (linear: 0 or 1 = full) */
void combat_set_mods(Actor *a, const ActorMods *m);
/* B16: values the modifiers change, for the HUD, the AI and tests */
int  combat_mag(const Actor *a);            /* magazine of the gun in hand incl. mag_bonus, 0 = no gun */
int  combat_dash_max(const Actor *a);       /* dash charges incl. dash_bonus */
int  combat_perfect_end(const Actor *a);    /* last perfect parry frame of a guard (4.3 + parry_bonus) */
int  combat_parry_end(const Actor *a);      /* last parry frame */
int  combat_weak_spot(const Combat *c, int att, int def);   /* V53: def shows att a weak spot now */

/* ---- status effects (status.h; B12). Returns 1 if the status was added or changed. */
int  combat_apply_status(Combat *c, int actor, StatusId id, int src);
int  combat_status_left(const Actor *a, StatusId id);      /* own frames left, rounded up; 0 = not active */
int  combat_status_stacks(const Actor *a, StatusId id);
int  combat_status_flags(const Actor *a);                  /* SF_* of everything running */
void combat_clear_status(Actor *a, StatusId id);

#endif
