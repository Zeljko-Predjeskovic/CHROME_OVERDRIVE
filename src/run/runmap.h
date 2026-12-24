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

#define RUN_ROOMS_MIN    4          /* the fight graph (core): start, shop, elite, exit, 0-2 combat rooms */
#define RUN_CORE_MAX     6
#define RUN_VENDORS_MAX  2          /* B21, R96: 1-2 vendor rooms on top of the core */
#define RUN_ROOMS_MAX    (RUN_CORE_MAX + RUN_VENDORS_MAX)
#define RUN_DOORS_MAX    6          /* doors per room (B21: 3 per wall at most) */
#define RUN_WALL_DOORS   3          /* doors on one wall at most */
#define RUN_PILLARS_MAX  8          /* EDITOR_SPEC D9: a room template holds up to 8 (was 2) */
#define RUN_PILLARS_GEN  2          /* R26: the random rooms get 0-2, as before the templates */
#define RUN_WAVES_MAX    6          /* waves per room (B17, R58) */
#define RUN_TIER_MAX     4          /* difficulty tier of the exit (B17, R57) */
#define RUN_WAVE_ENEMIES 6          /* enemies per wave at most (= WAVE_MAX of the arena mode); B17: runmap_wave_bodies */
#define RUN_DOOR_HALF    24         /* door opening: 48 E wide */
#define RUN_PILLAR_HALF  16         /* pillar: 32 x 32 E */
#define RUN_ROOM_HALF_MIN 150       /* arena half sizes, E (the wave arena is 230) */
#define RUN_ROOM_HALF_MAX 230
#define RUN_ENTRY_IN_GEN 40         /* = RUN_ENTRY_IN of run_flow.h: the entry spot stays free of pillars */

/* B21 (R96-R100): three vendor rooms after the B14 types; ROOM_SHOP stays the general shop */
typedef enum { ROOM_START, ROOM_COMBAT, ROOM_SHOP, ROOM_ELITE, ROOM_EXIT,
               ROOM_CLINIC, ROOM_WEAPONS, ROOM_BLACKMARKET, ROOM_TYPE_COUNT } RoomType;
static inline int runmap_is_vendor(int t) { return t == ROOM_CLINIC || t == ROOM_WEAPONS || t == ROOM_BLACKMARKET; }
/* no waves, no pillars, doors open from the start: the shop and the vendors */
static inline int runmap_peaceful(int t) { return t == ROOM_SHOP || runmap_is_vendor(t); }

/* the wall a door sits on: forward doors (deeper) on -y, back doors on +y (R27) */
typedef enum { WALL_YNEG, WALL_YPOS } RoomWall;

typedef struct {
    uint8_t wall;                  /* RoomWall */
    int16_t pos;                   /* centre along the wall (x), E */
    int8_t  to;                    /* room behind it */
} RoomDoor;

typedef struct { int16_t x, y; } RoomPillar;

/* enemies of one wave, per AiKind (index AI_STREET_PUNK..AI_ENFORCER; the boss is never in a wave) */
typedef struct {
    uint8_t n[AI_KIND_COUNT];
    uint8_t dropped;               /* R72: points of drones over the cap that became punks */
} RoomWave;

typedef struct {
    uint8_t type;                  /* RoomType */
    uint8_t depth;                 /* 0 = start; the exit is the deepest */
    uint8_t tier;                  /* B17, R57: difficulty 0 (start) .. RUN_TIER_MAX (exit) */
    uint8_t layer, slot;           /* position in the layer drawing (minimap) */
    int16_t hw, hh;                /* arena half width (x) and half depth (y), E */
    uint8_t ndoors, npillars, nwaves;
    RoomDoor door[RUN_DOORS_MAX];
    RoomPillar pillar[RUN_PILLARS_MAX];
    RoomWave wave[RUN_WAVES_MAX];
    uint32_t seed;                 /* for the AI brains of its enemies */
    uint8_t tpl;                   /* EDITOR_SPEC D8: index into the room templates, RUN_TPL_NONE = random room */
} Room;

typedef struct {
    uint32_t seed;
    int nrooms, nlayers;
    int layer_size[RUN_ROOMS_MAX];
    Room room[RUN_ROOMS_MAX];      /* room 0 = start, room nrooms-1 = exit */
} RunMap;

void runmap_generate(RunMap *m, uint32_t seed);
/* B21, R99: the fight graph alone (4-6 rooms, what runmap_generate made before B21); runmap_generate
 * is this map plus 1-2 vendor rooms, each set beside the rooms of a middle layer. The core rooms keep
 * their type, size, pillars, waves and seed; only their indices, slots and door positions move. */
void runmap_generate_core(RunMap *m, uint32_t seed);
int  runmap_vendor_count(const RunMap *m);
int  runmap_exit(const RunMap *m);                          /* index of the exit room */
int  runmap_connected(const RunMap *m, int a, int b);       /* a door from a to b */
int  runmap_door_to(const Room *r, int to);                 /* door index, or -1 */
/* B17 pacing (R56-R70 in docs/RUN_SPEC.md 12): every area holds several waves with rising
 * budgets; the difficulty follows the relative depth (tier), so 4- and 6-room maps both end at
 * tier 4. */
int  runmap_tier(int depth, int exit_depth);                /* R57: 0 .. RUN_TIER_MAX */
int  runmap_waves_for(RoomType type, int ncombat);          /* R58: waves of a room; ncombat = combat rooms of the map */
int  runmap_wave_razors(RoomType type, int w, int nwaves);  /* R61, R62: Razors in wave w */
int  runmap_wave_budget(RoomType type, int tier, int w, int nwaves);   /* R59: points of wave w, Razors included */
int  runmap_room_budget(const Room *r);                     /* all its waves less the dropped points (what runmap_room_cost must equal) */
int  runmap_tier_hp_pct(int tier);                          /* R63: enemy HP in percent of the spec value */
int  runmap_wave_bodies(int tier);                          /* R60: enemies in one wave at most (Razors included) */
int  runmap_wave_shooters(int tier, int razors);            /* R60: gunslingers + drones in one wave at most */
/* R71-R73 (user playtest 2026-12-23): drones are assistance, never the main force */
#define RUN_ROOM_DRONES  3          /* R72: drones in all waves of one room together */
int  runmap_wave_drones(int tier);                          /* R71: drones in one wave at most */
#define RUN_SWARM_TIER   3          /* R74: the drone swarm appears from this tier */
#define RUN_SWARM_PCT    35         /* R74: share of those rooms that hold one swarm */
int  runmap_room_swarms(const Room *r);                     /* swarms in all its waves (0 or 1) */
/* R101 (B24): the miniboss "Enforcer" guards the elite room from this tier, in the Razor's place
 * (the same wave, the same 5 points); below it the Razor stays */
#define RUN_ENFORCER_TIER 2
int  runmap_wave_enforcers(RoomType type, int tier, int w, int nwaves);   /* 0 or 1 */
int  runmap_room_enforcers(const Room *r);                  /* Enforcers in all its waves (0 or 1) */
int  runmap_kind_cost(AiKind kind);
int  runmap_wave_cost(const RoomWave *w);
int  runmap_wave_count(const RoomWave *w);
int  runmap_room_cost(const Room *r);                       /* all its waves */
const char *runmap_type_name(RoomType t);

/* ---- Hand-made room templates (docs/EDITOR_SPEC.md D8-D10, D21-D31): data/maps/rooms/<name>.json,
 * generated into src/gen/rooms_gen.c by `make data`. runmap_generate gives a room a template that
 * fits its type, tier and doors with ROOM_TPL_PCT percent (seeded); the template sets the size,
 * the pillars and the allowed door positions, its props replace the street dressing (decor.c) and
 * its spawn points place the waves (run_flow.c). Without templates the map is the old one. */
#define RUN_TPL_NONE       0xFF
#define ROOM_TPL_PCT       45       /* D22: share of the rooms that get a fitting template */
#define RUN_TPL_DOORS_MAX  5        /* allowed door centres per wall */
#define RUN_TPL_PROPS_MAX  16
#define RUN_TPL_SPAWNS_MAX 8
/* D10/D21 validation geometry (tools/mapgen/rooms.py reads these defines) */
#define RUN_TPL_BODY       12       /* body radius of the reachability check, E */
#define RUN_TPL_GRID       8        /* flood fill grid, E */
#define RUN_TPL_LANE       72       /* depth of the free lane in front of a door, E */
#define RUN_TPL_SPAWN_GAP  64       /* spawn points stay this far from every entry spot, E */
#define RUN_TPL_BOSS_CLEAR 24       /* the boss spot (0, +-35 % of hh) stays this far from pillars, E */
#define RUN_TPL_PROP_OUT   64       /* props stand at most this far outside the walls, E */

typedef struct { const char *sprite; int16_t x, y, h; } RoomTplProp;
typedef struct { int16_t x, y; } RoomTplSpawn;
typedef struct {
    const char *name;
    uint16_t types;                /* bit (1 << RoomType) per type it can be */
    uint8_t tier_min, tier_max, weight;
    int16_t hw, hh;
    uint8_t npillars, nprops, nspawns;
    uint8_t ndoors[2];             /* allowed door centres per RoomWall */
    int16_t door[2][RUN_TPL_DOORS_MAX];   /* ascending */
    RoomPillar pillar[RUN_PILLARS_MAX];
    RoomTplProp prop[RUN_TPL_PROPS_MAX];
    RoomTplSpawn spawn[RUN_TPL_SPAWNS_MAX];
} RoomTemplate;

/* the active table: NULL (the default) = the generated one; tests swap in their own */
void runmap_set_templates(const RoomTemplate *t, int n);
int  runmap_template_count(void);
void runmap_set_template_pct(int pct);                      /* tests: -1 = ROOM_TPL_PCT */
const RoomTemplate *runmap_template(int idx);              /* NULL for RUN_TPL_NONE or out of range */
/* need[wall]: doors the room needs on that wall at most */
int  runmap_template_fits(const RoomTemplate *t, int type, int tier, const int need[2]);

#endif
