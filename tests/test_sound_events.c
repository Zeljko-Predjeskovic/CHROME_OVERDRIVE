/* Which sound each combat event asks for (COMBAT_SPEC 12), as a list per game_update. */
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "audio/synth.h"

static Game s_g;
static int has(int id) { for (int i = 0; i < s_g.nsfx; i++) if (s_g.sfx[i] == id) return 1; return 0; }
static void fresh(void) { combat_tuning_reset(); game_init(&s_g); }
static void ev(CombatEventType t, int src, int dst, int amount) {
    s_g.nsfx = 0;
    CombatEvent e = { t, src, dst, amount };
    game_feedback(&s_g, &e);
}

TEST(sound_for_hits_light_heavy_and_on_the_player) {
    fresh();
    int P = s_g.player, E = P == 0 ? 1 : 0;
    ev(EV_HIT, P, E, 12);
    EXPECT(has(SFX_HIT_LIGHT));
    EXPECT(!has(SFX_HIT_HEAVY));
    ev(EV_HIT, P, E, 24);
    EXPECT(has(SFX_HIT_HEAVY));
    EXPECT(has(SFX_HIT_HEAVY_LOW));
    EXPECT(!has(SFX_HIT_LIGHT));
    ev(EV_HIT, E, P, 10);
    EXPECT(has(SFX_PLAYER_HURT));
    EXPECT(!has(SFX_HIT_LIGHT));
}

TEST(sound_for_defence) {
    fresh();
    int P = s_g.player, E = P == 0 ? 1 : 0;
    ev(EV_PARRY, P, E, 0);           EXPECT(has(SFX_PARRY));
    ev(EV_PERFECT_PARRY, P, E, 0);   EXPECT(has(SFX_PERFECT_PARRY)); EXPECT(has(SFX_PERFECT_RING)); EXPECT(!has(SFX_PARRY));
    ev(EV_BLOCK, E, P, 0);           EXPECT(has(SFX_BLOCK));
    ev(EV_DODGE, E, P, 0);           EXPECT(has(SFX_DODGE));
    ev(EV_PERFECT_DODGE, E, P, 0);   EXPECT(has(SFX_PERFECT_DODGE));
}

TEST(sound_for_stagger_finisher_overdrive_death) {
    fresh();
    int P = s_g.player, E = P == 0 ? 1 : 0;
    ev(EV_STAGGER, P, E, 0);         EXPECT(has(SFX_STAGGER));
    ev(EV_GUARD_BREAK, E, P, 0);     EXPECT(has(SFX_STAGGER));
    ev(EV_FINISHER, P, E, 0);        EXPECT(has(SFX_FINISHER)); EXPECT(has(SFX_FINISHER_LOW));
    ev(EV_OVERDRIVE_ON, P, P, 0);    EXPECT(has(SFX_OD_ON));
    ev(EV_OVERDRIVE_OFF, P, P, 0);   EXPECT(has(SFX_OD_OFF));
    ev(EV_DEATH, E, P, 0);           EXPECT(has(SFX_DEATH));
    ev(EV_DEATH, P, E, 0);           EXPECT(!has(SFX_DEATH));   /* an enemy dying: its hit already sounded */
}

TEST(sound_ids_are_not_repeated_in_one_frame) {
    fresh();
    int P = s_g.player, E = P == 0 ? 1 : 0;
    s_g.nsfx = 0;
    CombatEvent e = { EV_HIT, P, E, 12 };
    for (int i = 0; i < 5; i++) game_feedback(&s_g, &e);
    EXPECT_EQ(s_g.nsfx, 1);
}

TEST(sound_list_is_fresh_every_update_and_empty_while_paused) {
    fresh();
    s_g.sfx[0] = SFX_PARRY; s_g.nsfx = 1;
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT(!has(SFX_PARRY));
    game_update(&s_g, PAD_START, PAD_START, 128, 128);   /* pause */
    s_g.sfx[0] = SFX_PARRY; s_g.nsfx = 1;
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT_EQ(s_g.nsfx, 0);
}

TEST(sound_wave_clear) {
    fresh();
    for (int i = 0; i < s_g.cb.n; i++) if (i != s_g.player) s_g.cb.a[i].hp = 0, s_g.cb.a[i].alive = 0;
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT(has(SFX_WAVE_CLEAR));
}

TEST(sound_pitch_drops_during_player_overdrive) {
    fresh();
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT_EQ(s_g.sfx_pitch, 100);
    s_g.cb.a[s_g.player].od = 100 * FX_ONE;
    game_update(&s_g, PAD_L | PAD_R, PAD_L | PAD_R, 128, 128);
    for (int i = 0; i < 6; i++) game_update(&s_g, PAD_L | PAD_R, 0, 128, 128);
    EXPECT(s_g.cb.a[s_g.player].od_active);
    EXPECT_EQ(s_g.sfx_pitch, 50);
}

TEST(sound_danger_once_when_an_unparryable_attack_starts) {
    fresh();
    static Moveset red;
    int E = s_g.player == 0 ? 1 : 0;
    red = *s_g.cb.a[E].moves;
    red.act[ACT_LIGHT1].flags |= AF_UNPARRYABLE;
    s_g.cb.a[E].moves = &red;
    s_g.cb.a[E].act = ACT_LIGHT1;   /* as if the AI had just started it */
    s_g.cb.a[E].t = 0;
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT(has(SFX_DANGER));
    game_update(&s_g, 0, 0, 128, 128);
    EXPECT(!has(SFX_DANGER));
}

TEST(sound_for_shot_and_player_reload) {
    fresh();
    int P = s_g.player, E = P == 0 ? 1 : 0;
    ev(EV_SHOT, P, P, 11);           EXPECT(has(SFX_SHOT));
    ev(EV_SHOT, E, E, 3);            EXPECT(has(SFX_SHOT));
    ev(EV_RELOAD, P, P, 0);          EXPECT(has(SFX_RELOAD));
    ev(EV_RELOAD, E, E, 0);          EXPECT(!has(SFX_RELOAD));   /* enemies reload quietly */
}
