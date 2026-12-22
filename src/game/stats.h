/* Playtest numbers (ROADMAP 1a gate): what one tester did, minute by minute. Pure C. */
#pragma once
#include "combat/combat.h"

#define STATS_MINUTES 15            /* minute 15 and later share the last slot */
#define STATS_FRAMES_PER_MIN 3600

typedef struct {
    int reached;     /* enemy attacks that reached the player: parried + blocked + dodged + hits taken */
    int parries, perfect, blocks, dodges, hits_taken;
    int kills, deaths;
} StatsMinute;

typedef struct {
    int tester;                     /* 1, 2, 3 ... */
    int frames;                     /* play frames: fight running, not paused, not in the debug menu */
    int first_parry, first_perfect; /* play frame of the first one, -1 if none yet */
    int finishers, overdrives, best_wave;
    int debug_used;                 /* menu opened or slow motion: the numbers are not a clean test */
    int minute_done;                /* set when a minute just ended: its number, 1-based; cleared by the reader */
    StatsMinute m[STATS_MINUTES];
} PlayStats;

void stats_new_tester(PlayStats *s, int tester);
/* one play frame; returns 1 when it ended a minute */
int  stats_frame(PlayStats *s, int wave);
void stats_event(PlayStats *s, const CombatEvent *e, int player);
/* parried share of the attacks that reached the player in minute m (0-based), in %, -1 without attacks */
int  stats_parry_pct(const PlayStats *s, int m);
/* log lines; return their length */
int  stats_minute_line(const PlayStats *s, int m, char *out, int n);
int  stats_summary(const PlayStats *s, char *out, int n);
