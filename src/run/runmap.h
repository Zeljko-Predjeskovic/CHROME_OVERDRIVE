/* Run map (ROADMAP Phase 2, GDD 4 "district as a graph of modules"; proposals R21-R40 in
 * docs/RUN_SPEC.md). A seed gives a small graph of 4-6 rooms: start, combat rooms, one shop,
 * one elite (Razor) room and the exit (boss stand-in). Rooms sit in layers by depth; at least
 * one layer holds two rooms, so there are always 2 (sometimes 3) routes from start to exit.
 * Each room has a rectangular arena, pillars, doors on its walls and a wave list built from the
 * enemy kinds of ai.h. Pure C, no PSP calls, no floats in the generator: unit-tested on the PC. */
#ifndef RUN_RUNMAP_H
#define RUN_RUNMAP_H
#include <stdint.h>
#include "combat/ai.h"

#define RUN_ROOMS_MIN    4
#define RUN_ROOMS_MAX    6
#define RUN_DOORS_MAX    4          /* doors per room */
#define RUN_PILLARS_MAX  2
#define RUN_WAVES_MAX    2          /* waves per room */
#define RUN_WAVE_ENEMIES 6          /* enemies per wave at most (= WAVE_MAX of the arena mode) */
#define RUN_DOOR_HALF    24         /* door opening: 48 E wide */
#define RUN_PILLAR_HALF  16         /* pillar: 32 x 32 E */
#define RUN_ROOM_HALF_MIN 150       /* arena half sizes, E (the wave arena is 230) */
#define RUN_ROOM_HALF_MAX 230
#define RUN_ENTRY_IN_GEN 40         /* = RUN_ENTRY_IN of run_flow.h: the entry spot stays free of pillars */

typedef enum { ROOM_START, ROOM_COMBAT, ROOM_SHOP, ROOM_ELITE, ROOM_EXIT, ROOM_TYPE_COUNT } RoomType;

/* the wall a door sits on: forward doors (deeper) on -y, back doors on +y (R27) */
typedef enum { WALL_YNEG, WALL_YPOS } RoomWall;

typedef struct {
    uint8_t wall;                  /* RoomWall */
    int16_t pos;                   /* centre along the wall (x), E */
    int8_t  to;                    /* room behind it */
} RoomDoor;

typedef struct { int16_t x, y; } RoomPillar;

/* enemies of one wave, per AiKind (index AI_STREET_PUNK..AI_RAZOR) */
typedef struct { uint8_t n[AI_RAZOR + 1]; } RoomWave;

typedef struct {
    uint8_t type;                  /* RoomType */
    uint8_t depth;                 /* 0 = start; the exit is the deepest */
    uint8_t layer, slot;           /* position in the layer drawing (minimap) */
    int16_t hw, hh;                /* arena half width (x) and half depth (y), E */
    uint8_t ndoors, npillars, nwaves;
    RoomDoor door[RUN_DOORS_MAX];
    RoomPillar pillar[RUN_PILLARS_MAX];
    RoomWave wave[RUN_WAVES_MAX];
    uint32_t seed;                 /* for the AI brains of its enemies */
} Room;

typedef struct {
    uint32_t seed;
    int nrooms, nlayers;
    int layer_size[RUN_ROOMS_MAX];
    Room room[RUN_ROOMS_MAX];      /* room 0 = start, room nrooms-1 = exit */
} RunMap;

void runmap_generate(RunMap *m, uint32_t seed);
int  runmap_exit(const RunMap *m);                          /* index of the exit room */
int  runmap_connected(const RunMap *m, int a, int b);       /* a door from a to b */
int  runmap_door_to(const Room *r, int to);                 /* door index, or -1 */
/* enemy points a room of this type and depth spends (R30); 0 for start-less rooms like the shop */
int  runmap_budget(RoomType type, int depth);
int  runmap_kind_cost(AiKind kind);
int  runmap_wave_cost(const RoomWave *w);
int  runmap_wave_count(const RoomWave *w);
int  runmap_room_cost(const Room *r);                       /* all its waves */
const char *runmap_type_name(RoomType t);

#endif
