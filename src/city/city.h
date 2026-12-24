/* The open city, district data and geometry (docs/CITY_SPEC.md C5-C11). Owner: CORE.
 * The district is const data generated from data/city/<name>.json into src/gen/city_gen.c
 * (tools/mapgen/city.py). Pure C, no PSP calls: unit-tested. Append-only for other parts. */
#ifndef CITY_CITY_H
#define CITY_CITY_H
#include <stdint.h>

#define CITY_TILE        16         /* E per tile */
#define CITY_TW          160        /* tiles across (x) */
#define CITY_TH          160        /* tiles down (y) */
#define CITY_BLOCKS_MAX  160
#define CITY_ENTS_MAX    192
#define CITY_LANES_MAX   48
#define CITY_LANE_PTS    16
#define CITY_REACH       36.0f      /* E: interact reach (C4) */
#define CITY_HACK_REACH  48.0f      /* E: hack reach (C30) */

typedef enum { CG_VOID, CG_ROAD, CG_SIDEWALK, CG_CROSSWALK, CG_PLAZA, CG_ALLEY, CG_PARK, CG_WATER,
               CG_COUNT } CityGround;
static inline int city_ground_blocked(int g) { return g == CG_VOID || g == CG_WATER; }

typedef struct {
    int16_t x, y, w, h;             /* tiles */
    uint16_t height;                /* E */
    uint8_t style;                  /* facade set 0..7 (C33) */
    uint8_t roof;                   /* 0..3 */
    const char *sign;               /* neon sign sprite on the camera-facing facade, or NULL */
} CityBlock;

typedef enum { CE_NPC, CE_ENTRANCE, CE_TERMINAL, CE_JOBBOARD, CE_VENDOR, CE_CAMERA, CE_DOOR, CE_SHARD,
               CE_PROP, CE_SPAWN, CE_KIND_COUNT } CityEntKind;

/* entrance / door targets (C8) */
typedef enum { CT_NONE, CT_HIDEOUT, CT_RUN, CT_INFIL, CT_VENDOR, CT_WARP } CityTarget;

typedef struct {
    uint8_t kind;                   /* CityEntKind */
    uint8_t dir;                    /* 0..7, 0 = +x, 2 = +y (screen down-right) */
    int16_t x, y;                   /* E */
    const char *id;
    const char *sprite;             /* NULL = none / default for the kind */
    const char *dialogue;           /* npc / vendor: dialogue id, NULL = none */
    uint8_t target;                 /* CityTarget (entrance, door, vendor) */
    const char *target_id;          /* CT_WARP: entity id; CT_VENDOR: "clinic" | "weapons" | "blackmarket" | "shop" */
    int16_t a, b;                   /* kind parameters (C8) */
    uint8_t hour_from, hour_to;     /* present from..to (0, 24 = always; from > to wraps midnight) */
    uint8_t faction;                /* Faction (world.h), npc only */
    uint8_t hack;                   /* prop: 1 = hackable billboard (C30) */
    const char *flag;               /* "x" present when set, "!x" when not set, NULL = always */
    int8_t lore;                    /* terminal: lore index shown by its hack (C30), -1 = none; JSON `lore` */
} CityEnt;

typedef enum { CL_WALK, CL_DRIVE } CityLaneKind;
typedef struct {
    uint8_t kind, n, loop;
    int16_t x[CITY_LANE_PTS], y[CITY_LANE_PTS];   /* E */
} CityLane;

/* the generated ground rows are string literals of exactly CITY_TW escapes (no NUL): GCC 15 wants
 * the array marked as not a string */
#if defined(__GNUC__) && !defined(__clang__)
#define CITY_NONSTRING __attribute__((nonstring))
#else
#define CITY_NONSTRING
#endif

typedef struct {
    const char *name;
    uint8_t g[CITY_TH][CITY_TW] CITY_NONSTRING;   /* CityGround */
    int nblocks, nents, nlanes;
    CityBlock block[CITY_BLOCKS_MAX];
    CityEnt ent[CITY_ENTS_MAX];
    CityLane lane[CITY_LANES_MAX];
} CityMap;

/* the generated districts (src/gen/city_gen.c); index 0 = Neon Row */
extern const CityMap *const g_city_maps[];
extern const int g_city_map_count;

/* ---- geometry (city_map.c) */
const CityMap *city_map(int i);                          /* NULL if out of range */
int  city_ground_at(const CityMap *m, float x, float y); /* CG_VOID outside */
int  city_blocked(const CityMap *m, float x, float y, float r);   /* ground or building in a body of radius r */
int  city_block_at(const CityMap *m, float x, float y);  /* building index, -1 */
void city_move(const CityMap *m, float *x, float *y, float dx, float dy, float r);   /* slides along walls */
int  city_ent_find(const CityMap *m, const char *id);    /* -1 */
/* hours (C8, wrapping midnight) and the flag: flag(ctx, name) gets the name without the '!'
 * (NULL flag = every flag unset) */
int  city_ent_present(const CityEnt *e, int hour, int (*flag)(void *ctx, const char *name), void *ctx);
void city_spawn_point(const CityMap *m, float *x, float *y);
/* B23 CORE additions */
#define CITY_BODY_R      6.0f       /* E: the player's body against ground and buildings */
#define CITY_CHECK_GRID  8          /* C11: reachability grid (E) and body radius of the check */
#define CITY_CHECK_BODY  10.0f
int  city_door_index(const CityMap *m, int ent);         /* order of a CE_DOOR among the doors (world doors bit), -1 */
/* a free spot (body r) in front of entity ent, along its dir, at most `dist` E out; the entity's
 * own spot when nothing in front is free */
void city_front_of(const CityMap *m, int ent, float dist, float r, float *x, float *y);

#endif
