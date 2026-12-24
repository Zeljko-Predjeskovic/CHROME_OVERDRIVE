/* City life: pedestrians, cars, city hacks, heat, shards (CITY_SPEC C30-C32, C35, C36).
 * Owner: LIFE. Pure C, unit-tested. The renderer draws what life_drawables returns. */
#ifndef CITY_LIFE_H
#define CITY_LIFE_H
#include <stdint.h>
#include "city/city.h"

#define LIFE_PEDS_MAX 32
#define LIFE_CARS_MAX 10

typedef struct {
    const char *sprite;             /* sprite prefix, e.g. "civ_a" / "car_b" (anim.c style: _<dir>) */
    float x, y, h;                  /* E */
    float face;                     /* radians */
    uint8_t moving;                 /* walk / drive animation */
    uint8_t car;
} LifeSprite;

/* ---- LIFE's own numbers (C30, C31, C35); the tests and docs/CITY_SPEC.md 8.4 use them */
#define LIFE_PEDS_NEAR     24       /* C35: at most this many pedestrians near the screen */
#define LIFE_CARS_NEAR     8
#define LIFE_NEAR_R        340.0f   /* E: "near the screen"; spawns happen in LIFE_SPAWN_R..NEAR_R */
#define LIFE_SPAWN_R       260.0f   /* E: just outside the view */
#define LIFE_VIEW_R        300.0f   /* E: surplus life (night falls) only vanishes beyond this */
#define LIFE_FAR_R         480.0f   /* E: despawn distance */
#define LIFE_FAR_EVERY     4        /* far movers (beyond LIFE_NEAR_R) step every 4th frame, x4 */
#define LIFE_CAR_STOP      60.0f    /* E: a car stops for the player on the road this far ahead */
#define LIFE_CAR_GAP       28.0f    /* E: the smallest gap between two cars on a lane */
#define LIFE_HACK_FRAMES   30       /* C30: upload time */
#define LIFE_HACK_HOLD     12       /* frames of held up before the hack action shows (INPUT_HACK_HOLD) */
#define LIFE_CAM_OFF       1800     /* C30: a hacked camera is off for 30 s */
#define LIFE_CAM_RANGE     150.0f   /* C31: camera vision cone, E */
#define LIFE_CAM_HALF_DEG  35.0f    /* C31: +-35 degrees */
#define LIFE_HEAT_HACK     40       /* C31: heat per hack seen by a camera */
#define LIFE_HEAT_MAX      100
#define LIFE_HEAT_DECAY    60       /* frames per heat point (1 per second) */
#define LIFE_HEAT_ALLEY    4        /* in an alley heat decays 4x as fast and the patrol gives up */
#define LIFE_PATROL        1800     /* C31: the drone patrol follows for 30 s */
#define LIFE_RAM_FRAMES    120      /* C30: +1 RAM per 2 s in the city */
#define LIFE_MSG_FRAMES    150      /* city messages (lore, credits) */
#define LIFE_CAMS_MAX      32       /* cameras, terminals, billboards counted by their order in the map */

typedef struct {
    uint8_t on, lane, seg, sprite;
    int8_t dir;                     /* +1 / -1 along the lane (pedestrians ping-pong) */
    uint8_t blocked;                /* car: standing for the player (honked once) */
    int16_t pause;                  /* pedestrian: frames left of a short stop */
    float u;                        /* E along the current segment */
    float v, vmax;                  /* speed now / cruise, E per frame */
    float x, y;                     /* on the lane */
    float ox, oy;                   /* pedestrian: step-aside offset */
    float face;                     /* radians, direction of travel */
} LifeMover;

typedef struct {
    int nped, ncar;
    uint32_t rng;
    /* owner's fields after this line */
    int hack_ent;                   /* entity being hacked, -1 */
    int hack_frames;
    int hack_paid;                  /* RAM paid for the running upload (half comes back on abort) */
    int hack_sel;                   /* hackable entity whose action shows while up is held, -1 */
    int up_age;                     /* frames up has been held */
    uint32_t frame;
    LifeMover ped[LIFE_PEDS_MAX], car[LIFE_CARS_MAX];
    float cum[CITY_LANES_MAX][CITY_LANE_PTS + 1];   /* lane arc length at each point */
    uint8_t segs[2][CITY_LANES_MAX * CITY_LANE_PTS][2];   /* every segment (lane, seg) of the walk / drive lanes */
    int nsegs[2];
    int force_peds, force_cars;     /* >= 0: density override (cost test, debug), -1 = by hour */
    /* C30 hack state (not saved: terminals reset each day, cameras come back, billboards are fun) */
    uint16_t term_day;              /* world day the terminal bits belong to */
    uint32_t term_bits;             /* terminals hacked today, by terminal order */
    uint16_t cam_off[LIFE_CAMS_MAX];/* frames left, by camera order */
    uint32_t bb_flip, bb_rep;       /* billboards flipped now / that already paid street rep */
    /* C31 */
    int heat_frac;
    int patrol;                     /* frames left of the drone patrol */
    float drone_ang;
    int32_t ram_seen_regen;         /* combat's own RAM timer last frame (to not regenerate twice) */
    int ram_seen_ram;
    int ram_frames;                 /* C30: frames toward the next RAM point (only without combat's own refill) */
    int music;                      /* C36: MUS_CITY_DAY / NIGHT, held while a dialogue runs */
    int honks;                      /* cars that honked (SFX_HORN when on screen, C77) */
    char msg_buf[40];
} LifeState;

struct Game;
void life_init(struct Game *g, uint32_t seed);
void life_update(struct Game *g);                        /* pedestrians, cars, heat, hacks */
int  life_drawables(const struct Game *g, LifeSprite *out, int max);
/* C30: hold-up hack on a hackable entity in reach; 1 = handled this frame */
int  life_hack_input(struct Game *g, unsigned held, unsigned pressed);
/* interaction with terminal / camera / shard / hackable prop (core calls it for those kinds) */
void life_interact(struct Game *g, int ent);
/* 1 when the player may not use entrances (heat patrol, C31) */
int  life_blocks_entrances(const struct Game *g);

/* ---- LIFE additions */
/* C30: +1 RAM per 2 s for the player; life_update calls it (skips frames where combat already
 * regenerates the RAM, so it never counts twice) */
void life_ram_tick(struct Game *g);
/* C31: entering the hideout clears heat and the patrol (life_init does the same) */
void life_enter_hideout(struct Game *g);
/* C35: wanted pedestrians / cars near the screen at this hour (0..23) */
int  life_target_peds(int hour);
int  life_target_cars(int hour);
/* density override: -1 = by the hour (default), >= 0 = that many (the cost test fills 32 + 10) */
void life_force_density(struct Game *g, int peds, int cars);
/* C30: the nearest hackable entity in reach now (-1), its action text, and the shown action
 * (only while up has been held LIFE_HACK_HOLD frames: the HUD draws it), upload progress 0..1 */
int  life_hack_target(const struct Game *g);
const char *life_hack_action(const struct Game *g, int ent);
const char *life_hack_shown(const struct Game *g);
float life_hack_progress(const struct Game *g);
/* state of an entity for drawing and presence: LIFE_ENT_* bits */
enum { LIFE_ENT_GONE = 1, LIFE_ENT_OPEN = 2, LIFE_ENT_OFF = 4, LIFE_ENT_FLIPPED = 8, LIFE_ENT_DONE = 16 };
int  life_ent_state(const struct Game *g, int ent);
/* C31: 1 when a working camera sees the point (cone + line of sight past the buildings) */
int  life_camera_sees(const struct Game *g, float x, float y, int except_ent);
/* C32: the lore text of shard i; SYSTEMS' generated table replaces the weak stand-in (NULL) */
const char *lore_text(int i);

#endif
