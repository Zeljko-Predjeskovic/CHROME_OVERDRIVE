/* B23 contract (CITY_SPEC 7): weak stand-ins for every city function, so each part of the parallel
 * work builds and links on its own. An owner's real (strong) definition replaces the stand-in at
 * link time; when every part is merged this file holds nothing that is still used and is removed.
 * Behaviour of the stand-ins: nothing happens, nothing is found. */
#include <stddef.h>
#include "game/game.h"

#define WEAK __attribute__((weak))

/* ---- CORE: city.h, city_flow.h */
WEAK const CityMap *const g_city_maps[1] = { NULL };
WEAK const int g_city_map_count = 0;
WEAK const CityMap *city_map(int i) { (void)i; return NULL; }
WEAK int  city_ground_at(const CityMap *m, float x, float y) { (void)m; (void)x; (void)y; return CG_VOID; }
WEAK int  city_blocked(const CityMap *m, float x, float y, float r) { (void)m; (void)x; (void)y; (void)r; return 1; }
WEAK int  city_block_at(const CityMap *m, float x, float y) { (void)m; (void)x; (void)y; return -1; }
WEAK void city_move(const CityMap *m, float *x, float *y, float dx, float dy, float r) { (void)m; (void)x; (void)y; (void)dx; (void)dy; (void)r; }
WEAK int  city_ent_find(const CityMap *m, const char *id) { (void)m; (void)id; return -1; }
WEAK int  city_ent_present(const CityEnt *e, int hour, int (*flag)(void *, const char *), void *ctx) { (void)e; (void)hour; (void)flag; (void)ctx; return 1; }
WEAK void city_spawn_point(const CityMap *m, float *x, float *y) { (void)m; *x = 0; *y = 0; }
WEAK void city_enter(Game *g) { (void)g; }
WEAK void city_update(Game *g, unsigned held, unsigned pressed, int lx, int ly) { (void)g; (void)held; (void)pressed; (void)lx; (void)ly; }
WEAK void city_on_mission_end(Game *g, int won) { (void)g; (void)won; }
WEAK int  city_interactable(const Game *g) { (void)g; return -1; }
WEAK const char *city_prompt(const Game *g, int ent) { (void)g; (void)ent; return NULL; }

/* ---- SYSTEMS: world.h, dialogue.h, jobs.h */
WEAK void world_fresh(CityWorld *w) { *w = (CityWorld){0}; w->minute = 8 * 60; w->job = -1; }
WEAK void world_tick(CityWorld *w, int frames) { (void)w; (void)frames; }
WEAK void world_add_minutes(CityWorld *w, int minutes) { w->minute = (uint16_t)((w->minute + minutes) % 1440); }
WEAK int  world_hour(const CityWorld *w) { return w->minute / 60; }
WEAK int  world_is_night(const CityWorld *w) { int h = w->minute / 60; return h >= WORLD_NIGHT_FROM || h < WORLD_NIGHT_TO; }
WEAK int  world_flag_id(const char *name) { (void)name; return -1; }
WEAK int  world_flag(const CityWorld *w, const char *name) { (void)w; return name && name[0] == '!'; }
WEAK void world_set_flag(CityWorld *w, const char *name, int on) { (void)w; (void)name; (void)on; }
WEAK void world_rep_add(CityWorld *w, int faction, int delta) { (void)w; (void)faction; (void)delta; }
WEAK int  world_faction_id(const char *name) { (void)name; return -1; }
WEAK const char *world_faction_name(int faction) { (void)faction; return "?"; }
WEAK int  dlg_start(Game *g, const char *id, int ent) { (void)g; (void)id; (void)ent; return 0; }
WEAK int  dlg_active(const Game *g) { return g->city.dlg.active; }
WEAK void dlg_update(Game *g, unsigned pressed) { (void)pressed; g->city.dlg.active = 0; }
WEAK int  jobs_entrance(Game *g, int ent, JobMission *out, const char **msg) { (void)g; (void)ent; (void)out; *msg = "NO JOB HERE"; return 0; }
WEAK void jobs_on_mission_end(Game *g, const JobMission *m, int won) { (void)g; (void)m; (void)won; }
WEAK void jobs_board_open(Game *g) { (void)g; }
WEAK int  jobs_board_active(const Game *g) { return g->city.jobboard; }
WEAK void jobs_board_update(Game *g, unsigned pressed) { (void)pressed; g->city.jobboard = 0; }
WEAK const char *jobs_active_title(const Game *g) { (void)g; return NULL; }
WEAK int  jobs_active_target(const Game *g) { (void)g; return -1; }

/* ---- LIFE: life.h */
WEAK void life_init(Game *g, uint32_t seed) { (void)seed; g->city.life = (LifeState){0}; g->city.life.hack_ent = -1; }
WEAK void life_update(Game *g) { (void)g; }
WEAK int  life_drawables(const Game *g, LifeSprite *out, int max) { (void)g; (void)out; (void)max; return 0; }
WEAK int  life_hack_input(Game *g, unsigned held, unsigned pressed) { (void)g; (void)held; (void)pressed; return 0; }
WEAK void life_interact(Game *g, int ent) { (void)g; (void)ent; }
WEAK int  life_blocks_entrances(const Game *g) { (void)g; return 0; }

/* ---- SYSTEMS: draw_talk.h (the real one draws with gfx; the stand-in draws nothing) */
#include "game/draw_talk.h"
WEAK void draw_talk(const Game *g) { (void)g; }
