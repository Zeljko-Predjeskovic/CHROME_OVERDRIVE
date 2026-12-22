/* Lock-on (COMBAT_SPEC 4.5), hit magnetism (4.1) and L+R cancelling a fresh guard (8.2, F6). */
#include <math.h>
#include <string.h>
#include "test.h"
#include "combat/combat.h"

static Combat s_c;
static Intent s_in[CB_MAX_ACTORS];
enum { P = 0 };

/* player at the origin facing +x; enemies added by the test; nobody acts by itself */
static void setup(void) {
    combat_init(&s_c);
    combat_add(&s_c, &g_katana, 0, 100, 60, 0, 0);
    s_c.a[P].is_player = 1;
    memset(s_in, 0, sizeof(s_in));
}
static int enemy(float x, float y) { return combat_add(&s_c, &g_punk_knife, 1, 40, 30, x, y); }
static void step(void) {
    combat_step(&s_c, s_in);
    for (int i = 0; i < CB_MAX_ACTORS; i++) s_in[i].pressed = 0;
}
static float face_deg(void) { return atan2f(s_c.a[P].face_y, s_c.a[P].face_x) * 180.0f / 3.14159265f; }

TEST(lock_picks_nearest_in_the_front_arc_and_r_again_releases) {
    setup();
    enemy(-50, 0);                    /* nearer, but behind */
    int front = enemy(150, 0);
    enemy(0, 200);                    /* 90 degrees off: outside the 120 degree arc */
    EXPECT_EQ(combat_lock(&s_c, P), front);
    EXPECT_EQ(s_c.a[P].lock, front);
    EXPECT_EQ(combat_lock(&s_c, P), -1);
    EXPECT_EQ(s_c.a[P].lock, -1);
}

TEST(lock_falls_back_to_the_circle_but_not_beyond_220) {
    setup();
    int behind = enemy(-50, 0);
    EXPECT_EQ(combat_lock(&s_c, P), behind);
    setup();
    enemy(230, 0);
    EXPECT_EQ(combat_lock(&s_c, P), -1);
}

TEST(lock_ends_beyond_300_and_on_death) {
    setup();
    int e = enemy(150, 0);
    combat_lock(&s_c, P);
    s_c.a[e].x = 299;
    step();
    EXPECT_EQ(s_c.a[P].lock, e);
    s_c.a[e].x = 301;
    step();
    EXPECT_EQ(s_c.a[P].lock, -1);
    s_c.a[e].x = 150;
    combat_lock(&s_c, P);
    s_c.a[e].hp = 1;
    s_c.a[e].x = 25;
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    for (int i = 0; i < 8; i++) step();
    EXPECT_EQ(s_c.a[e].alive, 0);
    EXPECT_EQ(s_c.a[P].lock, -1);
}

TEST(locked_attack_turns_to_the_target) {
    setup();
    int e = enemy(0, 30);             /* straight below, player faces right */
    combat_lock(&s_c, P);
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    step();
    EXPECT(fabsf(face_deg() - 90.0f) < 1.0f);
    for (int i = 0; i < 6; i++) step();
    EXPECT_EQ(s_c.a[e].hp, 30);
}

TEST(magnetism_turns_unlocked_attacks_by_at_most_30_degrees) {
    setup();
    enemy(30, 14);                    /* 25 degrees off, 33 E away */
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    step();
    EXPECT(fabsf(face_deg() - 25.0f) < 1.0f);
    setup();
    enemy(19, 23);                    /* 50 degrees off */
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    step();
    EXPECT(fabsf(face_deg() - 30.0f) < 1.0f);
    setup();
    enemy(-30, 0);                    /* behind: no turn */
    s_in[P].pressed = s_in[P].held = IN_LIGHT;
    step();
    EXPECT(fabsf(face_deg()) < 1.0f);
}

TEST(locked_walking_keeps_facing_the_target) {
    setup();
    enemy(150, 0);
    combat_lock(&s_c, P);
    s_in[P].my = 1;
    for (int i = 0; i < 10; i++) step();
    float want = atan2f(0 - s_c.a[P].y, 150 - s_c.a[P].x) / 3.14159265f * 180.0f;   /* about -7 */
    EXPECT(fabsf(face_deg() - want) < 0.5f);
    EXPECT(s_c.a[P].y > 17.0f);
}

TEST(overdrive_right_after_guard_cancels_it_without_whiff) {
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    s_in[P].pressed = s_in[P].held = IN_GUARD;
    step(); step(); step();
    s_in[P].pressed = IN_OVERDRIVE;   /* L+R: the input layer lets go of the guard */
    s_in[P].held = 0;
    step();
    EXPECT_EQ(s_c.a[P].od_active, 1);
    EXPECT_EQ(s_c.a[P].act, ACT_IDLE);
    int whiffs = 0;
    for (int i = 0; i < 20; i++) { step(); whiffs += s_c.a[P].act == ACT_GUARD_WHIFF; }
    EXPECT_EQ(whiffs, 0);
}

TEST(overdrive_late_in_a_guard_keeps_the_guard) {
    setup();
    s_c.a[P].od = 100 * FX_ONE;
    s_in[P].pressed = s_in[P].held = IN_GUARD;
    for (int i = 0; i < 12; i++) step();
    s_in[P].pressed = IN_OVERDRIVE;
    step();
    EXPECT_EQ(s_c.a[P].od_active, 1);
    EXPECT_EQ(s_c.a[P].act, ACT_GUARD);
}

/* bodies (prototype rule, COMBAT_SPEC 4.6) */
TEST(overlapping_bodies_are_pushed_apart_evenly) {
    setup();
    int e = enemy(6, 0);
    step();
    float d = s_c.a[e].x - s_c.a[P].x;
    EXPECT(d >= 2 * CB_BODY_RADIUS - 0.01f);
    EXPECT(fabsf((s_c.a[e].x + s_c.a[P].x) * 0.5f - 3.0f) < 0.01f);   /* the middle stays */
}

TEST(walking_into_an_enemy_stops_at_its_body) {
    setup();
    int e = enemy(40, 0);
    s_in[P].mx = 1;
    for (int i = 0; i < 60; i++) step();
    EXPECT(s_c.a[e].x - s_c.a[P].x >= 2 * CB_BODY_RADIUS - 0.01f);
}

TEST(a_dash_passes_through_a_body) {
    setup();
    int e = enemy(30, 0);
    s_in[P].pressed = s_in[P].held = IN_DASH;
    for (int i = 0; i < 20; i++) step();
    EXPECT(s_c.a[P].x > s_c.a[e].x + 2 * CB_BODY_RADIUS);
}

TEST(bodies_at_the_same_spot_separate) {
    setup();
    int e = enemy(0, 0);
    step();
    float dx = s_c.a[e].x - s_c.a[P].x, dy = s_c.a[e].y - s_c.a[P].y;
    EXPECT(sqrtf(dx * dx + dy * dy) >= 2 * CB_BODY_RADIUS - 0.01f);
}

/* V6 (approved): with a lock, the guard faces the stick; without stick input, the lock target */
TEST(locked_guard_follows_the_stick_else_the_target) {
    setup();
    enemy(100, 0);                    /* lock target in front */
    combat_lock(&s_c, P);
    s_in[P].pressed = s_in[P].held = IN_GUARD;
    s_in[P].mx = -1;                  /* stick toward an attacker behind */
    step();
    EXPECT(fabsf(face_deg()) > 179.0f);
    setup();
    enemy(0, 100);                    /* lock target below */
    combat_lock(&s_c, P);
    s_in[P].pressed = s_in[P].held = IN_GUARD;
    step();
    EXPECT(fabsf(face_deg() - 90.0f) < 1.0f);
}
