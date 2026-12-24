/* music_pick (B21, docs/AUDIO_SPEC.md M9): the wanted MusicTrack from the game state alone.
 * The title screen is not a game state: main.c's title loop asks for MUS_TITLE itself. */
#include "game/music_pick.h"
#include "game/game.h"

static int boss_alive(const Game *g) {
    for (int i = 0; i < g->cb.n; i++)
        if (i != g->player && g->cb.a[i].alive && (int)g->ai.b[i].kind == MUSIC_BOSS_KIND) return 1;
    return 0;
}

static int pick_run(const Game *g) {
    const RunState *rs = &g->run;
    if (rs->phase == RP_DEAD) return MUS_NONE;        /* the death sound stands alone */
    if (rs->phase == RP_WON) return MUS_TITLE;        /* results screen */
    if (boss_alive(g)) return MUS_BOSS;
    const Room *r = &rs->map.room[rs->room];
    if (r->type == ROOM_SHOP) return MUS_SHOP;
    /* enemies on the floor, or a room whose waves are not all through (the pause between two
     * waves keeps the fight music) */
    if (game_enemies_alive(g) > 0 || (rs->phase == RP_FIGHT && !rs->cleared[rs->room])) return MUS_COMBAT;
    return MUS_RUN;
}

static int pick_stealth(const Game *g) {
    const SfState *f = &g->sf;
    if (f->phase == SF_DEAD) return MUS_NONE;
    if (f->phase == SF_REPORT) return MUS_TITLE;
    if (boss_alive(g)) return MUS_BOSS;
    if (f->st.alarm > 0) return MUS_ALARM;
    return MUS_INFIL;
}

/* B23 (AUDIO_SPEC M14): the city by the clock; life_update holds the track while a dialogue runs */
static int pick_city(const Game *g) {
    int held = g->city.life.music;
    if (held == MUS_CITY_DAY || held == MUS_CITY_NIGHT) return held;
    return world_is_night(&g->run.meta.city) ? MUS_CITY_NIGHT : MUS_CITY_DAY;
}

int music_pick(const Game *g) {
    if (g->mode == GAME_MODE_HUB) return MUS_HUB;   /* B21 merge: the hideout */
    if (g->mode == GAME_MODE_CITY) return pick_city(g);
    switch (g->mode) {
    case GAME_MODE_RUN:     return pick_run(g);
    case GAME_MODE_STEALTH: return pick_stealth(g);
    default:                                          /* the endless waves (debug MODE) */
        if (g->state == GS_DEAD) return MUS_NONE;
        if (boss_alive(g)) return MUS_BOSS;
        return MUS_COMBAT;
    }
}
