#include <math.h>
#include "test.h"
#include "input.h"

static InputState s_in;
static unsigned s_prev;

/* one frame with these buttons held (pressed = newly down), stick centred, no camera turn */
static PadOut frame(unsigned held) {
    unsigned pressed = held & ~s_prev;
    s_prev = held;
    return input_map(&s_in, held, pressed, 128, 128, 0);
}
static void reset(void) { input_init(&s_in); s_prev = 0; }

TEST(face_buttons_map_to_attacks_dash_and_shot) {
    reset();
    PadOut o = frame(PAD_SQUARE | PAD_TRIANGLE | PAD_CROSS | PAD_CIRCLE);
    EXPECT_EQ(o.intent.pressed, IN_LIGHT | IN_HEAVY | IN_DASH | IN_SHOOT);
    EXPECT_EQ(o.intent.held, IN_LIGHT | IN_HEAVY | IN_DASH | IN_SHOOT);
    o = frame(PAD_TRIANGLE);
    EXPECT_EQ(o.intent.pressed, 0);
    EXPECT_EQ(o.intent.held, IN_HEAVY);
}

TEST(l_guards_at_once) {
    reset();
    PadOut o = frame(PAD_L);
    EXPECT_EQ(o.intent.pressed, IN_GUARD);
    EXPECT(o.intent.held & IN_GUARD);
}

TEST(l_then_r_within_4_frames_is_overdrive_once) {
    reset();
    frame(PAD_L);
    frame(PAD_L);
    frame(PAD_L);
    PadOut o = frame(PAD_L | PAD_R);                 /* R on L's 4th frame */
    EXPECT_EQ(o.intent.pressed & IN_OVERDRIVE, IN_OVERDRIVE);
    EXPECT_EQ(o.intent.held & IN_GUARD, 0);          /* the guard is let go */
    EXPECT_EQ(o.lock, 0);
    int more = 0, locks = 0, guards = 0;
    for (int i = 0; i < 20; i++) {
        o = frame(PAD_L | PAD_R);
        more += (o.intent.pressed & IN_OVERDRIVE) != 0;
        locks += o.lock;
        guards += (o.intent.held & IN_GUARD) != 0;
    }
    EXPECT_EQ(more, 0);
    EXPECT_EQ(locks, 0);
    EXPECT_EQ(guards, 0);
}

TEST(r_then_l_within_4_frames_is_overdrive_without_lock) {
    reset();
    PadOut o = frame(PAD_R);
    EXPECT_EQ(o.lock, 0);
    o = frame(PAD_R | PAD_L);
    EXPECT(o.intent.pressed & IN_OVERDRIVE);
    EXPECT_EQ(o.intent.pressed & IN_GUARD, 0);
    int locks = 0;
    for (int i = 0; i < 10; i++) locks += frame(PAD_R | PAD_L).lock;
    EXPECT_EQ(locks, 0);
}

TEST(l_then_r_after_5_frames_is_guard_and_lock) {
    reset();
    for (int i = 0; i < 5; i++) frame(PAD_L);
    PadOut o = frame(PAD_L | PAD_R);
    EXPECT_EQ(o.intent.pressed & IN_OVERDRIVE, 0);
    EXPECT(o.intent.held & IN_GUARD);
    int locks = 0;
    for (int i = 0; i < 6; i++) locks += frame(PAD_L | PAD_R).lock;
    EXPECT_EQ(locks, 1);
}

TEST(r_alone_locks_after_the_chord_window_once) {
    reset();
    int first = -1;
    for (int i = 0; i < 10; i++) if (frame(PAD_R).lock && first < 0) first = i;
    EXPECT_EQ(first, INPUT_CHORD);                   /* frames 0..3 wait for an L */
    int locks = 0;
    for (int i = 0; i < 10; i++) locks += frame(PAD_R).lock;
    EXPECT_EQ(locks, 0);
}

TEST(quick_r_tap_still_locks) {
    reset();
    frame(PAD_R);
    int locks = 0;
    for (int i = 0; i < 6; i++) locks += frame(0).lock;
    EXPECT_EQ(locks, 1);
}

TEST(stick_has_a_deadzone_and_full_tilt_is_one) {
    reset();
    PadOut o = input_map(&s_in, 0, 0, 128 + 30, 128, 0);   /* 0.24: inside the dead zone */
    EXPECT(o.intent.mx == 0 && o.intent.my == 0);
    o = input_map(&s_in, 0, 0, 255, 128, 0);
    EXPECT(fabsf(o.intent.mx - 1.0f) < 0.01f);
    o = input_map(&s_in, 0, 0, 255, 255, 0);                /* corner: not faster than 1 */
    EXPECT(sqrtf(o.intent.mx * o.intent.mx + o.intent.my * o.intent.my) <= 1.001f);
}

TEST(stick_is_turned_by_the_camera_yaw) {
    reset();
    /* camera turned 45 degrees: pushing up on screen walks diagonally in the world */
    PadOut o = input_map(&s_in, 0, 0, 128, 0, 45);
    EXPECT(fabsf(o.intent.mx - (-0.7071f)) < 0.02f);
    EXPECT(fabsf(o.intent.my - (-0.7071f)) < 0.02f);
}

TEST(start_pauses_select_maps_up_hacks) {
    reset();
    PadOut o = frame(PAD_START);
    EXPECT_EQ(o.pause, 1);
    o = frame(PAD_SELECT);
    EXPECT_EQ(o.map, 1);
    o = frame(PAD_UP);
    EXPECT(!(o.intent.pressed & IN_HACK));      /* V24: a tap goes out on release (holding opens the choice) */
    o = frame(0);
    EXPECT(o.intent.pressed & IN_HACK);
}
