/* Frame rate from vblanks, clock from the timed loop. */
#include "test.h"
#include "core/framerate.h"

TEST(framerate_counts_vblanks_per_frame) {
    FrameRate f = { 0 };
    unsigned v = 1000;
    fr_frame(&f, v);                               /* first call only starts the clock */
    EXPECT_EQ(f.frames, 0u);
    for (int i = 0; i < 60; i++) fr_frame(&f, ++v);
    EXPECT_EQ(f.frames, 60u);
    EXPECT_EQ(f.vblanks, 60u);
    EXPECT_EQ(f.missed, 0u);
    EXPECT_EQ(f.longest, 1u);
    EXPECT_EQ(fr_fps_x10(&f), 599);                /* 59.94 Hz display */
}

TEST(framerate_sees_missed_vblanks) {
    FrameRate f = { 0 };
    unsigned v = 5;
    fr_frame(&f, v);
    for (int i = 0; i < 30; i++) fr_frame(&f, v += 2);   /* every frame 2 vblanks: 30 fps */
    fr_frame(&f, v += 5);                                /* one hitch */
    EXPECT_EQ(f.frames, 31u);
    EXPECT_EQ(f.vblanks, 65u);
    EXPECT_EQ(f.missed, 34u);
    EXPECT_EQ(f.longest, 5u);
    EXPECT(fr_fps_x10(&f) >= 285 && fr_fps_x10(&f) <= 287);
}

TEST(framerate_window_reset_keeps_the_clock) {
    FrameRate f = { 0 };
    fr_frame(&f, 10);
    fr_frame(&f, 13);
    fr_reset_window(&f);
    EXPECT_EQ(f.frames, 0u);
    EXPECT_EQ(fr_fps_x10(&f), 0);
    fr_frame(&f, 14);                              /* measured from 13, not restarted */
    EXPECT_EQ(f.frames, 1u);
    EXPECT_EQ(f.vblanks, 1u);
    EXPECT_EQ(f.longest, 1u);
}

TEST(framerate_survives_vcount_wrap) {
    FrameRate f = { 0 };
    fr_frame(&f, 0xFFFFFFFFu);
    fr_frame(&f, 0u);
    EXPECT_EQ(f.vblanks, 1u);
    EXPECT_EQ(f.missed, 0u);
}

TEST(clock_from_loop_time) {
    EXPECT_EQ(FR_LOOP_US_AT_333, 90900u);           /* B2: 9000000 / 99 MHz; B4: 90807 us */
    EXPECT_EQ(fr_mhz_from_loop_us(90807), 333);
    EXPECT_EQ(fr_mhz_from_loop_us(66300), 456);    /* the same loop 1.37x faster: ARK "443" */
    EXPECT_EQ(fr_mhz_from_loop_us(0), 0);
}
