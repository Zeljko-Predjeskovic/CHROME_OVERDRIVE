/* City life: pedestrians, cars, city hacks, heat, shards (CITY_SPEC C30-C32, C35, C36).
 * Owner: LIFE. Pure C, unit-tested. The renderer draws what life_drawables returns. */
#ifndef CITY_LIFE_H
#define CITY_LIFE_H
#include <stdint.h>

#define LIFE_PEDS_MAX 32
#define LIFE_CARS_MAX 10

typedef struct {
    const char *sprite;             /* sprite prefix, e.g. "civ_a" / "car_b" (anim.c style: _<dir>) */
    float x, y, h;                  /* E */
    float face;                     /* radians */
    uint8_t moving;                 /* walk / drive animation */
    uint8_t car;
} LifeSprite;

typedef struct {
    int nped, ncar;
    uint32_t rng;
    /* owner's fields after this line */
    int hack_ent;                   /* entity being hacked, -1 */
    int hack_frames;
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

#endif
