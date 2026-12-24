/* City world state (world.h; CITY_SPEC C12-C14, C21, C23): the clock, reputation, flags by name
 * through the generated table (src/gen/flags_gen.c), done jobs, shards and doors. Pure C. */
#include <stdio.h>
#include <string.h>
#include "city/world.h"
#include "city/jobs.h"
#include "gen/flags_gen.h"
#include "gen/lore_gen.h"

#define FRAMES_PER_MINUTE (WORLD_HOUR_FRAMES / 60)   /* 30 */

static int bit_get(const uint8_t *b, int nbits, int i) { return i >= 0 && i < nbits && (b[i >> 3] >> (i & 7)) & 1; }
static void bit_put(uint8_t *b, int nbits, int i, int on) {
    if (i < 0 || i >= nbits) return;
    if (on) b[i >> 3] |= (uint8_t)(1u << (i & 7));
    else b[i >> 3] &= (uint8_t)~(1u << (i & 7));
}

void world_fresh(CityWorld *w) {
    memset(w, 0, sizeof(*w));
    w->minute = WORLD_WAKE_MINUTE;
    w->job = -1;
}

void world_new_day(CityWorld *w) {
    const JobTable *t = jobs_table();   /* C21: repeatable jobs come back */
    for (int j = 0; j < t->njobs && j < WORLD_JOBS_MAX; j++)
        if (t->job[j].repeat) bit_put(w->jobs_done, WORLD_JOBS_MAX, j, 0);
}

void world_add_minutes(CityWorld *w, int minutes) {
    if (minutes <= 0) return;
    int m = w->minute + minutes;
    while (m >= 1440) {
        m -= 1440;
        if (w->day < 0xFFFF) w->day++;
        world_new_day(w);
    }
    w->minute = (uint16_t)m;
}

void world_tick(CityWorld *w, int frames) {
    if (frames <= 0) return;
    int f = w->frac + frames;
    int add = f / FRAMES_PER_MINUTE;
    w->frac = (uint16_t)(f % FRAMES_PER_MINUTE);
    world_add_minutes(w, add);
}

void world_sleep(CityWorld *w) {
    int to = WORLD_WAKE_MINUTE - w->minute;
    if (to <= 0) to += 1440;
    w->frac = 0;
    world_add_minutes(w, to);
}

int world_hour(const CityWorld *w) { return w->minute / 60; }
int world_is_night(const CityWorld *w) {
    int h = world_hour(w);
    return h >= WORLD_NIGHT_FROM || h < WORLD_NIGHT_TO;
}

int world_flag_id(const char *name) {
    if (!name) return -1;
    for (int i = 0; i < g_flag_count && i < WORLD_FLAGS_MAX; i++)
        if (strcmp(g_flag_names[i], name) == 0) return i;
    return -1;
}
int world_flag_get(const CityWorld *w, int id) { return bit_get(w->flags, WORLD_FLAGS_MAX, id); }
void world_flag_put(CityWorld *w, int id, int on) { bit_put(w->flags, WORLD_FLAGS_MAX, id, on); }

int world_flag(const CityWorld *w, const char *name) {
    if (!name) return 0;
    int neg = name[0] == '!';
    int on = world_flag_get(w, world_flag_id(name + neg));   /* unknown = not set */
    return neg ? !on : on;
}

void world_set_flag(CityWorld *w, const char *name, int on) {
    if (name && name[0] == '!') { name++; on = !on; }
    world_flag_put(w, world_flag_id(name), on);
}

void world_rep_add(CityWorld *w, int faction, int delta) {
    if (faction < 0 || faction >= FAC_COUNT) return;
    int r = w->rep[faction] + delta;
    if (r < WORLD_REP_MIN) r = WORLD_REP_MIN;
    if (r > WORLD_REP_MAX) r = WORLD_REP_MAX;
    w->rep[faction] = (int8_t)r;
}

static const char *const k_fac[FAC_COUNT] = { "jackals", "machine", "fixers", "street" };
int world_faction_id(const char *name) {
    for (int i = 0; name && i < FAC_COUNT; i++)
        if (strcmp(k_fac[i], name) == 0) return i;
    return -1;
}
const char *world_faction_name(int f) { return f >= 0 && f < FAC_COUNT ? k_fac[f] : "?"; }

int  world_job_done(const CityWorld *w, int j) { return bit_get(w->jobs_done, WORLD_JOBS_MAX, j); }
void world_set_job_done(CityWorld *w, int j, int on) { bit_put(w->jobs_done, WORLD_JOBS_MAX, j, on); }
int  world_shard(const CityWorld *w, int i) { return bit_get(w->shards, WORLD_SHARDS_MAX, i); }
void world_set_shard(CityWorld *w, int i) { bit_put(w->shards, WORLD_SHARDS_MAX, i, 1); }
int  world_shards_found(const CityWorld *w) {
    int n = 0;
    for (int i = 0; i < WORLD_SHARDS_MAX; i++) n += world_shard(w, i);
    return n;
}
int  world_door_open(const CityWorld *w, int i) { return bit_get(w->doors, WORLD_DOORS_MAX, i); }
void world_set_door(CityWorld *w, int i) { bit_put(w->doors, WORLD_DOORS_MAX, i, 1); }

void world_add_credits(CityWorld *w, int delta) {
    long long c = (long long)w->credits + delta;
    w->credits = (int32_t)(c < 0 ? 0 : c > WORLD_CREDITS_MAX ? WORLD_CREDITS_MAX : c);
}

int world_take_credits(CityWorld *w) {
    int c = w->credits > 0 ? w->credits : 0;
    w->credits = 0;
    return c;
}

const char *lore_text(int i) { return i >= 0 && i < g_lore_count ? g_lore[i] : NULL; }

void world_clock_text(const CityWorld *w, char *out, int n) {
    snprintf(out, (size_t)n, "%02d:%02d DAY %d", w->minute / 60, w->minute % 60, w->day + 1);
}
