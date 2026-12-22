/* CHROME//OVERDRIVE combat core (docs/COMBAT_SPEC.md).
 *
 * Pure C, no PSP calls: unit-tested on the PC. One system for everybody: the player and every
 * enemy are Actors; input or AI only writes an Intent, the rules below decide what happens.
 * The step runs at a fixed 60 Hz. Every actor has its own time factor (Overdrive, hitstop),
 * kept in fixed point (1/256 frame) so results are exact and replays are deterministic. */
#ifndef COMBAT_COMBAT_H
#define COMBAT_COMBAT_H
#include <stdint.h>

#define FX_ONE 256                 /* one frame in fixed point */
#define FX(f) ((int32_t)((f) * FX_ONE))
#define CB_MAX_ACTORS 16
#define CB_MAX_EVENTS 64
#define CB_BUFFER_FRAMES 8
#define CB_BODY_RADIUS 8.0f   /* bodies keep 16 E apart; a dash passes through (prototype rule) */         /* spec 3.2: a press waits this many frames */

/* ---- intents: what an actor wants this frame (pressed = new this frame) */
enum {
    IN_LIGHT = 1 << 0, IN_HEAVY = 1 << 1, IN_DASH = 1 << 2, IN_GUARD = 1 << 3,
    IN_SHOOT = 1 << 4, IN_OVERDRIVE = 1 << 5, IN_HACK = 1 << 6,
};
typedef struct { uint16_t pressed, held; float mx, my; } Intent;

/* ---- actions */
typedef enum {
    ACT_IDLE, ACT_LIGHT1, ACT_LIGHT2, ACT_LIGHT3, ACT_HEAVY, ACT_HEAVY_COMBO, ACT_DASH_ATTACK,
    ACT_DASH, ACT_GUARD, ACT_GUARD_WHIFF, ACT_STAGGER, ACT_RECOIL, ACT_FINISHER, ACT_COUNT
} ActionId;

enum { AF_UNPARRYABLE = 1, AF_SUPERARMOR = 2 };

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
} Moveset;

extern const Moveset g_katana;      /* player and Razor (spec 4.1) */
extern const Moveset g_punk_knife;  /* Street Punk (spec 11) */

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
    int ram;

    const Moveset *moves;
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
    int finisher_target;

    int lock;                    /* lock-on target, -1 = none (4.5) */
    int32_t hitstop;                     /* real frames left, fixed */
    int32_t time;                        /* this frame's time factor, fixed (spec 8.1) */
    uint8_t buf_age[8];                  /* per intent bit: frames since press, 0 = none */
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
} CombatEventType;
typedef struct { CombatEventType type; int src, dst, amount; } CombatEvent;

typedef struct {
    Actor a[CB_MAX_ACTORS];
    int n;
    uint32_t frame;
    int32_t world_time;                  /* fixed */
    CombatEvent ev[CB_MAX_EVENTS];       /* this step's events (for effects and sound) */
    int nev;
    int ev_total[16];                    /* all events since combat_init, per type */
} Combat;

void combat_init(Combat *c);
/* adds an actor at (x, y) facing right; returns its index */
int  combat_add(Combat *c, const Moveset *m, int team, int hp, int poise, float x, float y);
void combat_step(Combat *c, const Intent *in);     /* in[i] for actor i */
int  combat_count(const Combat *c, CombatEventType t);   /* events of a type since combat_init */
int  combat_phase(const Actor *a);                 /* 0 startup, 1 active, 2 recovery, -1 not an attack */
/* R: lock the nearest enemy (4.5) or release the lock; returns the target or -1 */
int combat_lock(Combat *c, int i);
uint32_t combat_hash(const Combat *c);

#endif
