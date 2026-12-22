/* Real frame rate from the display's vblank counter (sceDisplayGetVcount), and the CPU clock
 * from a timed loop. Pure C so the host tests cover it. */
#pragma once

typedef struct {
    unsigned last_vcount;
    int started;
    unsigned frames, vblanks;          /* this window */
    unsigned missed;                   /* frames that took more than one vblank: extra vblanks summed */
    unsigned longest;                  /* longest frame in vblanks */
} FrameRate;

void fr_reset_window(FrameRate *f);
/* call once per presented frame with the current vblank count */
void fr_frame(FrameRate *f, unsigned vcount);
/* frames per second x10 over the window (599 = 59.9 fps), with the PSP's 59.94 Hz display */
int  fr_fps_x10(const FrameRate *f);

/* The boot loop in main.c ran about 90.9 ms on the PSP-3000 (B2: 90909 us, B4: 90807 us) while the
 * firmware reported 333 MHz: MHz from loop time, assuming that run was stock 333 (not measured
 * independently). Only comparable between builds with the same loop and flags. */
#define FR_LOOP_US_AT_333 90900u
int fr_mhz_from_loop_us(unsigned us);
