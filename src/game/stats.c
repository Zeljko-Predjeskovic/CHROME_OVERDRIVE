#include <stdio.h>
#include <string.h>
#include "game/stats.h"

void stats_new_tester(PlayStats *s, int tester) {
    memset(s, 0, sizeof(*s));
    s->tester = tester;
    s->first_parry = s->first_perfect = -1;
}

static StatsMinute *now(PlayStats *s) {
    int m = s->frames / STATS_FRAMES_PER_MIN;
    return &s->m[m < STATS_MINUTES ? m : STATS_MINUTES - 1];
}

int stats_frame(PlayStats *s, int wave) {
    if (wave > s->best_wave) s->best_wave = wave;
    if (++s->frames % STATS_FRAMES_PER_MIN) return 0;
    s->minute_done = s->frames / STATS_FRAMES_PER_MIN;
    return 1;
}

void stats_event(PlayStats *s, const CombatEvent *e, int player) {
    StatsMinute *m = now(s);
    switch (e->type) {
    case EV_PARRY:
    case EV_PERFECT_PARRY:   /* a perfect parry is a parry */
        if (e->src != player) break;
        m->parries++; m->reached++;
        if (s->first_parry < 0) s->first_parry = s->frames;
        if (e->type == EV_PERFECT_PARRY) {
            m->perfect++;
            if (s->first_perfect < 0) s->first_perfect = s->frames;
        }
        break;
    case EV_BLOCK:          if (e->dst == player) { m->blocks++; m->reached++; } break;
    case EV_DODGE:
    case EV_PERFECT_DODGE:  if (e->dst == player) { m->dodges++; m->reached++; } break;
    case EV_HIT:            if (e->dst == player) { m->hits_taken++; m->reached++; } break;
    case EV_DEATH:          if (e->dst == player) m->deaths++; else m->kills++; break;
    case EV_FINISHER:       if (e->src == player) s->finishers++; break;
    case EV_OVERDRIVE_ON:   if (e->src == player) s->overdrives++; break;
    default: break;
    }
}

int stats_parry_pct(const PlayStats *s, int m) {
    const StatsMinute *x = &s->m[m];
    return x->reached ? x->parries * 100 / x->reached : -1;
}

static void clock_str(int frames, char *out, int n) {
    if (frames < 0) snprintf(out, (size_t)n, "-");
    else snprintf(out, (size_t)n, "%d:%02d", frames / 3600, frames / 60 % 60);
}

int stats_minute_line(const PlayStats *s, int m, char *out, int n) {
    const StatsMinute *x = &s->m[m];
    int pct = stats_parry_pct(s, m);
    return snprintf(out, (size_t)n, "T%d min %d: attacks %d, parried %d%% (%d, perfect %d), blocked %d, dodged %d, hit %d, kills %d, deaths %d",
                    s->tester, m + 1, x->reached, pct < 0 ? 0 : pct, x->parries, x->perfect, x->blocks, x->dodges,
                    x->hits_taken, x->kills, x->deaths);
}

int stats_summary(const PlayStats *s, char *out, int n) {
    char total[16], fp[16], fpp[16], m5[16];
    int kills = 0, deaths = 0, p5 = stats_parry_pct(s, 4);
    for (int i = 0; i < STATS_MINUTES; i++) { kills += s->m[i].kills; deaths += s->m[i].deaths; }
    clock_str(s->frames, total, sizeof(total));
    clock_str(s->first_parry, fp, sizeof(fp));
    clock_str(s->first_perfect, fpp, sizeof(fpp));
    if (p5 < 0) snprintf(m5, sizeof(m5), "-"); else snprintf(m5, sizeof(m5), "%d%%", p5);
    return snprintf(out, (size_t)n, "T%d total %s, first parry %s, perfect %s, best wave %d, kills %d, deaths %d, fin %d, OD %d, min 5 parried %s%s",
                    s->tester, total, fp, fpp, s->best_wave, kills, deaths, s->finishers, s->overdrives, m5,
                    s->debug_used ? ", DEBUG USED" : "");
}
