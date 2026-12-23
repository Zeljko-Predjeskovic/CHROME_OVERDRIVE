/* Infiltration simulation (docs/STEALTH_SPEC.md S7-S18). STUB */
#pragma GCC diagnostic ignored "-Wunused-parameter"
#include <string.h>
#include "stealth/stealth.h"
void st_begin(Stealth *s, uint32_t seed) { (void)seed; s->phase = ST_PLAYING; }
void st_start(Stealth *s, uint32_t seed, int level) { memset(s, 0, sizeof(*s)); st_generate(&s->map, seed, level); st_begin(s, seed); }
void st_step(Stealth *s, const Combat *c, int player, float stick01, const StNoise *noise, Intent *out, StEvents *ev) { memset(ev, 0, sizeof(*ev)); }
int  st_interact(Stealth *s, float px, float py, int held, StEvents *ev) { return -1; }
int  st_obj_near(const Stealth *s, float px, float py) { return -1; }
int  st_obj_need(StObjKind k) { return 0; }
int  st_guard_of(const Stealth *s, int actor) { return -1; }
int  st_cam_of(const Stealth *s, int actor) { return -1; }
int  st_aggressive(const Stealth *s, int actor) { return 0; }
int  st_takedown_ok(const Stealth *s, const Combat *c, int player, int target) { return 0; }
void st_on_takedown(Stealth *s, int guard) {}
void st_on_hit(Stealth *s, int actor) {}
void st_cam_hack(Stealth *s, int cam, int32_t frames) {}
StRating st_rating(const Stealth *s) { return RATE_GHOST; }
