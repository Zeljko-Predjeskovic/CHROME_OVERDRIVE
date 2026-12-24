/* The hideout (B21, H1-H24 in docs/HUB_SPEC.md): one small room the player walks in after the
 * title and after every run or infiltration. Up near a station opens it: the mission terminal
 * (RUN / INFILTRATION), the fixer's upgrade bench (permanent upgrades for DATA) and the records
 * wall. DATA is earned by every run and infiltration, won or lost, and kept on death.
 * The hub is a game mode: g->mode == GAME_MODE_HUB (music and drawing detect it by that).
 * Pure C, no PSP calls: unit-tested. Drawing is in draw_hub.c. */
#ifndef GAME_HUB_H
#define GAME_HUB_H
#include <stdint.h>
#include "run/meta.h"

/* ---- the room (E): walls at +-HUB_HW / +-HUB_HH; the camera looks at the -x and -y walls */
#define HUB_HW        120
#define HUB_HH        80
#define HUB_REACH     30.0f        /* H3: E from a station at which up opens it */
#define HUB_START_X   0.0f
#define HUB_START_Y   40.0f
#define HUB_SUMMARY_MIN 30         /* the summary ignores X this long */
#define HUB_MSG_FRAMES  60
#define HUB_BODY_R    8.0f         /* the player against the station blocks */

/* ---- permanent upgrades (H9-H12) */
typedef enum {
    HUB_UPG_FRAME,      /* +10 max HP per tier */
    HUB_UPG_RAM,        /* +2 RAM per tier */
    HUB_UPG_SEED,       /* run: +40 credits at the start per tier */
    HUB_UPG_COLDBOOT,   /* +25 Overdrive energy at the start per tier */
    HUB_UPG_FIELD,      /* run: 1 level-up offer per tier at the start */
    HUB_UPG_IMPLANT,    /* run: a random implant, installed */
    HUB_UPG_HAMMER,     /* the mono hammer in the 2nd melee slot */
    HUB_UPG_SHOTGUN,    /* the shotgun instead of the pistol */
    HUB_UPG_MEDIC,      /* +10 % heal on a cleared area / between floors per tier */
    HUB_UPG_GHOST,      /* infiltration: dash noise -10 E per tier */
    HUB_UPG_LOOP,       /* infiltration: CAM LOOP +5 s per tier */
    HUB_UPG_MINER,      /* +10 % DATA per tier */
    HUB_UPG_COUNT
} HubUpgrade;
#define HUB_TIERS_MAX 3
typedef struct {
    const char *name;
    const char *desc;              /* one line, what one tier does */
    uint8_t tiers;
    int16_t cost[HUB_TIERS_MAX];   /* DATA for tier 1, 2, 3 */
} HubUpgradeDef;
extern const HubUpgradeDef g_hub_upgrades[HUB_UPG_COUNT];

typedef enum { HUB_BUY_OK, HUB_BUY_MAXED, HUB_BUY_NO_DATA, HUB_BUY_BAD } HubBuy;
int    hub_upgrade_cost(const MetaState *m, int id);   /* DATA for the next tier, -1 = maxed / bad id */
HubBuy hub_buy(MetaState *m, int id);                  /* pays and raises the tier */
int    hub_tiers_owned(const MetaState *m);
int    hub_tiers_total(void);

/* ---- DATA (H6-H8) */
int hub_data_for_run(int kills, int depth, int won, int miner_tier);
int hub_infil_score(const int *rating, int floors);    /* GHOST 3, SILENT 2, LOUD 1, unplayed 0 */
int hub_data_for_infil(int floors_done, int score, int takedowns, int won, int miner_tier);

/* ---- what the upgrades give at the start of a run / infiltration (H13) */
int   hub_perk_hp(const MetaState *m);
int   hub_perk_ram(const MetaState *m);
int   hub_perk_credits(const MetaState *m);
int   hub_perk_od(const MetaState *m);                 /* energy 0..100 (not fixed point) */
int   hub_perk_heal_pct(const MetaState *m);           /* added to the heal percent */
float hub_perk_dash_noise(const MetaState *m, float base);
int   hub_perk_cam_loop(const MetaState *m);           /* frames added to CAM LOOP */

/* ---- stations (H2-H4) */
enum { HUB_ST_MISSION, HUB_ST_FIXER, HUB_ST_RECORDS, HUB_ST_STREET, HUB_STATIONS };   /* B23 (H25): STREET = out to the city */
typedef struct { const char *name; float x, y; float bw, bd; } HubStation;   /* bw x bd: the block */
extern const HubStation g_hub_stations[HUB_STATIONS];
int hub_station_near(float x, float y);                /* station within HUB_REACH, -1 = none */

/* ---- screens */
typedef enum { HUB_SCR_NONE, HUB_SCR_SUMMARY, HUB_SCR_MISSION, HUB_SCR_UPGRADES, HUB_SCR_RECORDS } HubScreen;
enum { HUB_MIS_RUN, HUB_MIS_INFIL, HUB_MIS_BACK, HUB_MIS_ITEMS };
enum { HUB_SUM_NONE, HUB_SUM_RUN, HUB_SUM_INFIL };
#define HUB_UPG_ROWS 7             /* rows of the upgrade list on screen */

typedef struct {
    int kind;                      /* HUB_SUM_* */
    int won, data, kills, depth, score, floors;
    uint32_t unlocks;              /* new meta unlocks */
} HubSummary;

typedef struct {
    int screen;                    /* HubScreen */
    int sel, scroll;
    int near;                      /* station in reach, -1 = none */
    int timer;                     /* frames on the current screen */
    uint32_t seed;                 /* the next mission's seed comes from it */
    int abandon_armed;             /* pause: the first triangle asks, the second goes (H23) */
    HubSummary sum;                /* the last run or infiltration (summary screen, end overlay) */
    const char *msg;
    int msg_frames;
    int missions;                  /* missions started from the hub (log, tests) */
} HubState;

struct Game;
/* H1: to the hideout (after the title, after a run or infiltration). seed 0 keeps the old one.
 * B23 (CITY_SPEC C3): a mission started from the city (g->city.from_city) goes back to the city
 * instead (city_on_mission_end) */
void hub_enter(struct Game *g, uint32_t seed);
/* called by game.c's new_run in hub mode: player already reset, puts it in the room */
void hub_begin(struct Game *g);
void hub_update(struct Game *g, unsigned held, unsigned pressed, int lx, int ly);
/* H6/H7: a run / infiltration ended: meta counts, DATA, summary, meta_dirty */
void hub_on_run_end(struct Game *g, int won);
void hub_on_infil_end(struct Game *g, int won);
/* H13: the upgrades onto the fresh player (run_begin, sf_begin) */
void hub_apply_run_start(struct Game *g, int stealth);
/* H23: input while paused in a run or infiltration; 1 = it went to the hub */
int  hub_pause_input(struct Game *g, unsigned pressed);
/* the records wall, line k; 0 = no more lines */
int  hub_records_line(const MetaState *m, int k, char *out, int n);
/* the mission seed the terminal will use next */
uint32_t hub_mission_seed(const struct Game *g);

#endif
