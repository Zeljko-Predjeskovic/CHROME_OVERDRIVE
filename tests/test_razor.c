/* Razor, the elite (COMBAT_SPEC 11; proposals V20-V23), and the debug spawn. */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"
#include "combat/ai.h"
#include "game/game.h"

static Combat s_c;
static Ai s_ai;
static Intent s_in[CB_MAX_ACTORS];
enum { P = 0, R = 1 };

static void razor_field(uint32_t seed, float dist) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100000, 100000, 0, 0);
    s_c.a[P].is_player = 1;
    combat_add(&s_c, &g_katana, 1, 120, 80, dist, 0);
    s_c.a[R].elite = 1;
    s_c.a[R].face_x = -1;
    ai_init(&s_ai, P);
    ai_add(&s_ai, R, AI_RAZOR, seed);
    memset(s_in, 0, sizeof(s_in));
}
static void tick_with(unsigned player_press) {
    memset(s_in, 0, sizeof(s_in));
    ai_step(&s_ai, &s_c, s_in);
    s_in[P].pressed = s_in[P].held = (uint16_t)player_press;
    combat_step(&s_c, s_in);
}
static void tick(void) { tick_with(0); }
static int parried_by_razor(void) {
    int n = 0;
    for (int k = 0; k < s_c.nev; k++)
        n += (s_c.ev[k].type == EV_PARRY || s_c.ev[k].type == EV_PERFECT_PARRY) && s_c.ev[k].src == R;
    return n;
}
static int light(ActionId a) { return a == ACT_LIGHT1 || a == ACT_LIGHT2 || a == ACT_LIGHT3; }

/* the player mashes light on a Razor held in place; counts lights started while its blade glows */
static void mash(uint32_t seed, int steps, int *attempts, int *parries, int *early) {
    razor_field(seed, 26);
    g_tune.melee_tokens = 0;                     /* Razor only defends here */
    ActionId was = ACT_IDLE;
    for (int s = 0; s < steps; s++) {
        s_c.a[R].x = 26; s_c.a[R].y = 0;       /* held in place; it turns by itself */
        int reading = ai_razor_reading(&s_ai, R);
        tick_with(s % 4 == 0 ? IN_LIGHT : 0);
        ActionId now = s_c.a[P].act;
        int started = light(now) && (now != was || s_c.a[P].frame == 1);
        if (started && reading) (*attempts)++;
        int p = parried_by_razor();
        *parries += p;
        if (p && !reading) (*early)++;
        was = now;
    }
}

TEST(razor_never_parries_the_first_two_hits) {
    int parries = 0;
    for (uint32_t seed = 1; seed <= 40; seed++) {
        razor_field(seed, 26);
        g_tune.melee_tokens = 0;
        for (int s = 0; s < 60; s++) {
            s_c.a[R].x = 26; s_c.a[R].y = 0;
            tick_with(s == 0 || s == 30 ? IN_LIGHT : 0);   /* two single lights, not a chain */
            parries += parried_by_razor();
        }
        EXPECT_EQ(combat_count(&s_c, EV_HIT), 2);
    }
    EXPECT_EQ(parries, 0);
}

TEST(razor_blade_glows_after_two_hits_and_fades) {
    razor_field(7, 26);
    g_tune.melee_tokens = 0;
    tick_with(IN_LIGHT);
    for (int s = 0; s < 29; s++) { s_c.a[R].x = 26; tick(); }
    EXPECT_EQ(combat_count(&s_c, EV_HIT), 1);
    EXPECT(!ai_razor_reading(&s_ai, R));
    tick_with(IN_LIGHT);
    for (int s = 0; s < 12; s++) { s_c.a[R].x = 26; tick(); }
    EXPECT_EQ(combat_count(&s_c, EV_HIT), 2);
    EXPECT(ai_razor_reading(&s_ai, R));
    for (int s = 0; s < 70; s++) { s_c.a[R].x = 26; tick(); }
    EXPECT(!ai_razor_reading(&s_ai, R));         /* 60 frames without a hit */
}

TEST(razor_parries_about_30_percent_of_lights_once_reading) {
    int attempts = 0, parries = 0, early = 0;
    for (uint32_t seed = 1; seed <= 60; seed++) mash(seed, 80, &attempts, &parries, &early);
    EXPECT(attempts >= 60);
    EXPECT_EQ(early, 0);
    EXPECT(parries * 100 >= attempts * 15);
    EXPECT(parries * 100 <= attempts * 45);
}

TEST(razor_parry_is_a_real_guard_parry) {
    int attempts = 0, parries = 0, early = 0;
    uint32_t seed = 1;
    for (; seed <= 60 && parries == 0; seed++) mash(seed, 80, &attempts, &parries, &early);
    EXPECT(parries > 0);
    EXPECT(s_c.a[P].poise < s_c.a[P].poise_max);     /* the attacker loses poise (4.3) */
    EXPECT(s_c.a[R].od > 0);
}

TEST(razor_attacks_with_chains_and_heavies) {
    razor_field(3, 25);
    int hits = 0, chain = 0, heavy = 0;
    for (int s = 0; s < 3000; s++) {
        tick();
        for (int k = 0; k < s_c.nev; k++) hits += s_c.ev[k].type == EV_HIT && s_c.ev[k].dst == P;
        chain |= s_c.a[R].act == ACT_LIGHT2 || s_c.a[R].act == ACT_LIGHT3;
        heavy |= s_c.a[R].act == ACT_HEAVY;
    }
    EXPECT(hits >= 10);
    EXPECT(chain);
    EXPECT(heavy);
}

TEST(razor_shares_the_melee_tokens) {
    combat_tuning_reset();
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100000, 100000, 0, 0);
    s_c.a[P].is_player = 1;
    ai_init(&s_ai, P);
    int r = combat_add(&s_c, &g_katana, 1, 120, 80, 40, 0);
    s_c.a[r].elite = 1;
    ai_add(&s_ai, r, AI_RAZOR, 5);
    for (int i = 0; i < 3; i++) {
        int e = combat_add(&s_c, &g_punk_knife, 1, 40, 30, -40, (float)(i * 30 - 30));
        ai_add(&s_ai, e, AI_STREET_PUNK, 50u + (uint32_t)i);
    }
    int worst = 0;
    for (int s = 0; s < 1800; s++) {
        tick();
        int n = 0;
        for (int i = 1; i <= 4; i++) { ActionId a = s_c.a[i].act; n += a >= ACT_LIGHT1 && a <= ACT_DASH_ATTACK; }
        if (n > worst) worst = n;
    }
    EXPECT(worst <= 2);
}

/* V22: 30 frames of warning, 90 own frames of overdrive, at most once per 1200 frames */
TEST(razor_overdrive_is_announced_and_short) {
    razor_field(11, 90);
    g_tune.melee_tokens = 0;                     /* no trading blows: hitstop would stretch the 90 frames */
    s_c.a[R].od = 100 * FX_ONE;
    int on[3] = { -1, -1, -1 }, off = -1, non = 0, warned_before = 0, warned_31 = 1, half = 1;
    int warn_hist[2600] = { 0 };
    for (int s = 0; s < 2600; s++) {
        warn_hist[s] = ai_od_warning(&s_ai, R);
        tick();
        for (int k = 0; k < s_c.nev; k++) {
            if (s_c.ev[k].type == EV_OVERDRIVE_ON && s_c.ev[k].src == R && non < 3) on[non++] = s;
            if (s_c.ev[k].type == EV_OVERDRIVE_OFF && s_c.ev[k].src == R && off < 0) off = s;
        }
        if (s_c.a[R].od_active && !s_c.a[P].od_active && s_c.a[P].hitstop == 0) half &= s_c.a[P].time == FX_ONE / 2;
    }
    EXPECT(on[0] >= 600 + 29);                   /* V22: warning after 600 frames (step 0 is the first), then 30 */
    if (on[0] >= 30) {
        warned_before = warn_hist[on[0]] && warn_hist[on[0] - 29];
        warned_31 = on[0] >= 31 ? warn_hist[on[0] - 31] : warn_hist[0];
    }
    EXPECT(warned_before);
    EXPECT(!warned_31);
    EXPECT(off - on[0] >= 88 && off - on[0] <= 92);
    EXPECT(on[1] < 0 || on[1] - on[0] >= 1200);
    EXPECT(on[1] > 0);                           /* it does come back */
    EXPECT(half);                                /* F1: the player runs at 0.5 meanwhile */
}

/* ------------------------------------------------------------ game: spawn, waves, debug */
static Game s_g;
static unsigned s_prev;
static void pad(unsigned held) { game_update(&s_g, held, held & ~s_prev, 128, 128); s_prev = held; }
static void tapb(unsigned b) { pad(b); pad(0); }
static void idle(int n) { for (int i = 0; i < n; i++) game_update(&s_g, 0, 0, 128, 128); }
static void clear_wave(void) {
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
    idle(WAVE_PAUSE + 2);
}
static int count_kind(AiKind k) {
    int n = 0;
    for (int i = 0; i < s_g.cb.n; i++) n += s_g.cb.a[i].alive && s_g.ai.b[i].kind == k;
    return n;
}

TEST(razor_spawns_with_120_hp_80_poise_katana_elite) {
    combat_tuning_reset();
    game_init(&s_g);
    int id = game_debug_spawn(&s_g, AI_RAZOR);
    EXPECT(id >= 0);
    const Actor *a = &s_g.cb.a[id];
    EXPECT_EQ(a->hp, 120);
    EXPECT_EQ(a->poise_max, 80 * FX_ONE);
    EXPECT(a->elite);
    EXPECT(a->moves == &g_katana);
    EXPECT(a->gun == 0);
    EXPECT_EQ(a->od, 100 * FX_ONE);
    EXPECT_EQ(s_g.ai.b[id].kind, AI_RAZOR);
}

TEST(razor_waves_6_9_12_replace_a_punk) {
    game_init(&s_g);
    for (int w = 0; w < 5; w++) clear_wave();
    EXPECT_EQ(s_g.wave, 6);
    EXPECT_EQ(count_kind(AI_RAZOR), 1);
    EXPECT_EQ(count_kind(AI_GUNSLINGER), 2);
    EXPECT_EQ(count_kind(AI_DRONE), 1);          /* B20, R73: one drone at most */
    EXPECT_EQ(count_kind(AI_STREET_PUNK), 2);
    clear_wave();
    EXPECT_EQ(count_kind(AI_RAZOR), 0);
    clear_wave(); clear_wave();
    EXPECT_EQ(s_g.wave, 9);
    EXPECT_EQ(count_kind(AI_RAZOR), 1);
    EXPECT_EQ(game_enemies_alive(&s_g), WAVE_MAX);
}

TEST(debug_spawn_any_enemy_in_front) {
    combat_tuning_reset();
    game_init(&s_g);
    s_prev = 0;
    pad(0);
    tapb(PAD_SELECT);
    while (s_g.dbg.sel != DBG_SPAWN) tapb(PAD_DOWN);
    char line[48];
    game_menu_line(DBG_SPAWN, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "PUNK") != 0);
    const char *names[] = { "PUNK", "GUNSLINGER", "DRONE", "RAZOR", "SWARM", "BOSS", "ENFORCER" };   /* B20 swarm, B21 boss, B24 Enforcer last */
    AiKind kinds[] = { AI_STREET_PUNK, AI_GUNSLINGER, AI_DRONE, AI_RAZOR, AI_SWARM, AI_BOSS, AI_ENFORCER };
    for (int k = 0; k < 7; k++) {
        game_menu_line(DBG_SPAWN, &s_g, line, sizeof(line));
        EXPECT(strstr(line, names[k]) != 0);
        int before = game_enemies_alive(&s_g), kb = count_kind(kinds[k]);
        tapb(PAD_CROSS);
        EXPECT_EQ(game_enemies_alive(&s_g), before + 1);
        EXPECT_EQ(count_kind(kinds[k]), kb + 1);
        tapb(PAD_RIGHT);
    }
    game_menu_line(DBG_SPAWN, &s_g, line, sizeof(line));
    EXPECT(strstr(line, "ENFORCER") != 0);      /* stops at the last kind */
    EXPECT(s_g.dbg.open);                        /* the menu stays open */
    int drone = -1;
    for (int i = 0; i < s_g.cb.n; i++) if (s_g.cb.a[i].alive && s_g.ai.b[i].kind == AI_DRONE) drone = i;
    EXPECT(drone >= 0 && s_g.cb.a[drone].hover && s_g.cb.a[drone].gun == &g_drone_gun);
    const Actor *p = &s_g.cb.a[s_g.player];
    float dx = s_g.cb.a[drone].x - p->x, dy = s_g.cb.a[drone].y - p->y;
    float d = sqrtf(dx * dx + dy * dy);
    EXPECT(d > 60 && d < 140);
}

TEST(debug_spawn_stays_inside_the_arena_and_pool) {
    combat_tuning_reset();
    game_init(&s_g);
    s_g.cb.a[s_g.player].x = ARENA_HALF - 5;
    s_g.cb.a[s_g.player].face_x = 1; s_g.cb.a[s_g.player].face_y = 0;
    int id = game_debug_spawn(&s_g, AI_STREET_PUNK);
    EXPECT(id >= 0 && s_g.cb.a[id].x <= ARENA_HALF);
    int ok = 0;
    for (int k = 0; k < 40; k++) ok += game_debug_spawn(&s_g, AI_STREET_PUNK) >= 0;
    EXPECT(s_g.cb.n <= CB_MAX_ACTORS);
    EXPECT(ok > 0);
}

TEST(debug_spawn_in_the_wave_pause_is_fought_first) {
    combat_tuning_reset();
    game_init(&s_g);
    clear_wave();
    EXPECT_EQ(s_g.wave, 2);
    for (int i = 0; i < s_g.cb.n; i++)
        if (i != s_g.player && s_g.cb.a[i].alive) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
    idle(1);
    EXPECT_EQ(s_g.state, GS_WAVE_CLEAR);
    int id = game_debug_spawn(&s_g, AI_GUNSLINGER);
    EXPECT(id >= 0);
    EXPECT_EQ(s_g.state, GS_FIGHT);
    idle(WAVE_PAUSE + 5);
    EXPECT_EQ(s_g.wave, 2);                      /* no new wave on top of it */
    EXPECT_EQ(game_enemies_alive(&s_g), 1);
}

