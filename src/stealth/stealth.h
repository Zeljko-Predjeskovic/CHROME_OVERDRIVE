/* Infiltration mode (docs/STEALTH_SPEC.md S1-S20): maze map, guards with vision cones and a
 * detection meter, cameras, objectives, noise, rating. Pure C, no PSP calls: unit-tested on the PC.
 * The fight itself stays the combat system: guards and the player are combat actors. While a guard
 * is not ALERT, st_step writes its Intent (patrol, investigate); once ALERT, the normal AI drives it. */
#ifndef STEALTH_H
#define STEALTH_H
#include <stdint.h>
#include "combat/combat.h"

#define ST_TILE        16          /* E per tile */
#define ST_TW          48          /* tiles across (x) */
#define ST_TH          40          /* tiles down (y) */
#define ST_GUARDS_MAX  12
#define ST_CAMS_MAX    8
#define ST_OBJ_MAX     8
#define ST_WAYPTS      8
#define ST_LEVELS      3           /* floors per infiltration (S2) */

/* tile kinds (low 4 bits) and flags */
enum { ST_FLOOR, ST_WALL, ST_DOOR_LOCKED, ST_EXIT };
#define ST_KIND(t)   ((t) & 15)
#define ST_DARK      0x10          /* S7: a player standing here is seen at half range */
#define ST_SEEN      0x20          /* S20: the player has seen this tile (fog of war) */

typedef enum { MIS_CODES, MIS_RESCUE, MIS_DATA } StMission;
typedef enum { OBJ_TERMINAL, OBJ_VAULT, OBJ_HOSTAGE, OBJ_SERVER, OBJ_KEYCARD, OBJ_CACHE } StObjKind;
typedef enum { GS_PATROL, GS_SUSPICIOUS, GS_ALERT, GS_SEARCH, GS_DOWN } StGuardState;
typedef enum { RATE_GHOST, RATE_SILENT, RATE_LOUD } StRating;
typedef enum { ST_PLAYING, ST_WON, ST_LOST } StPhase;

typedef struct {
    float x, y;                    /* spawn, E */
    int   kind;                    /* AiKind of the guard (punk or gunslinger) */
    int   nwp;
    float wx[ST_WAYPTS], wy[ST_WAYPTS];   /* patrol loop, E */
} StGuardSpawn;

typedef struct {
    float x, y;                    /* on a wall face, E */
    float base;                    /* centre of the sweep, radians (0 = +x) */
} StCamSpawn;

typedef struct { StObjKind kind; float x, y; } StObjSpawn;

typedef struct {
    uint8_t t[ST_TH][ST_TW];       /* tile kind | flags */
    int level;
    StMission mission;
    float start_x, start_y, exit_x, exit_y;
    int ng, ncam, nobj;
    StGuardSpawn g[ST_GUARDS_MAX];
    StCamSpawn cam[ST_CAMS_MAX];
    StObjSpawn obj[ST_OBJ_MAX];
} StMap;

/* map: generation and geometry */
void st_generate(StMap *m, uint32_t seed, int level);   /* level 0..ST_LEVELS-1 */
void st_tile_center(int tx, int ty, float *x, float *y);
int  st_tile_of(float x, float y, int *tx, int *ty);   /* 0 outside the map */
int  st_blocked(const StMap *m, float x, float y);     /* wall, locked door or outside */
/* moves a body of radius r from (x,y) by (dx,dy), sliding along walls */
void st_move(const StMap *m, float *x, float *y, float dx, float dy, float r);
int  st_los(const StMap *m, float x0, float y0, float x1, float y1);   /* 1 = nothing blocks */
/* point inside a cone at (cx,cy) facing `face` (radians), half angle, range, with line of sight */
int  st_sees(const StMap *m, float cx, float cy, float face, float half, float range, float x, float y);

typedef struct {
    int actor;                     /* combat actor, -1 if none */
    StGuardState st;
    float meter;                   /* S8, 0..1 */
    float face;                    /* view direction, radians */
    int wp;
    float lx, ly;                  /* last known player / noise / body position */
    int32_t timer;                 /* frames left in SUSPICIOUS look-around / SEARCH */
    int lost;                      /* frames since it last saw the player (ALERT) */
} StGuard;

typedef struct {
    float face;                    /* current direction */
    float meter;
    int32_t off;                   /* frames left blind; -1 = shut down for good (S15) */
    int actor;                     /* combat actor used as lock-on / hack target, -1 if none */
    uint32_t phase;
} StCam;

typedef struct { int done; int32_t progress; } StObj;   /* progress in frames (S4, S17) */

/* bits of StEvents.flags, for banners and sounds */
enum {
    STE_SUSPICIOUS = 1, STE_SPOTTED = 2, STE_ALARM = 4, STE_ALARM_END = 8, STE_OBJ = 16,
    STE_EXIT_OPEN = 32, STE_WON = 64, STE_LOST = 128, STE_REINFORCE = 256, STE_CAM_OFF = 512,
};
typedef struct {
    unsigned flags;
    int obj;                       /* the objective that changed (STE_OBJ) */
    float rx, ry;                  /* where a reinforcement drone should appear (STE_REINFORCE) */
} StEvents;

typedef struct {
    StMap map;
    StGuard g[ST_GUARDS_MAX];
    StCam cam[ST_CAMS_MAX];
    StObj obj[ST_OBJ_MAX];
    StPhase phase;
    int codes, codes_need;         /* MIS_CODES */
    int has_key;
    int hostage_free;              /* MIS_RESCUE: the hostage follows */
    float hx, hy;                  /* hostage position */
    int exit_open;
    int32_t alarm;                 /* frames of alarm left (S16), 0 = none */
    int32_t alarm_age;
    int reinforcements;
    int seen_ever, alarm_ever, kills, takedowns, credits;
    uint32_t frame;
} Stealth;

/* noise of this frame at the player's position (S11), filled by the game */
typedef struct { float radius; float x, y; } StNoise;

/* sets up the floor: guards and cameras get actor -1, the game assigns them after spawning */
void st_start(Stealth *s, uint32_t seed, int level);
/* one frame. c: the fight (player and guard positions, alive flags); out: intents of all actors,
 * already filled by ai_step - st_step overwrites the intents of guards that are not ALERT */
void st_step(Stealth *s, const Combat *c, int player, float stick01, const StNoise *noise,
             Intent *out, StEvents *ev);
/* S17: up held this frame at (px,py); returns the objective worked on, or -1 (then up is a hack) */
int  st_interact(Stealth *s, float px, float py, int held, StEvents *ev);
int  st_guard_of(const Stealth *s, int actor);        /* guard index of a combat actor, or -1 */
int  st_cam_of(const Stealth *s, int actor);
int  st_aggressive(const Stealth *s, int actor);      /* ALERT: the combat AI may drive it */
/* S12: a silent takedown of `target` by the player is possible right now */
int  st_takedown_ok(const Stealth *s, const Combat *c, int player, int target);
void st_on_takedown(Stealth *s, int guard);
void st_on_hit(Stealth *s, int actor);                /* a guard was hit: ALERT at once (S9) */
void st_cam_hack(Stealth *s, int cam, int32_t frames); /* S15: -1 = shut down for good */
StRating st_rating(const Stealth *s);

#endif
