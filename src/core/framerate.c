#include "core/framerate.h"

void fr_reset_window(FrameRate *f) {
    f->frames = f->vblanks = f->missed = f->longest = 0;
}

void fr_frame(FrameRate *f, unsigned vcount) {
    if (!f->started) {
        f->started = 1;
        f->last_vcount = vcount;
        return;
    }
    unsigned d = vcount - f->last_vcount;    /* unsigned: survives the wrap */
    f->last_vcount = vcount;
    f->frames++;
    f->vblanks += d;
    if (d > 1) f->missed += d - 1;
    if (d > f->longest) f->longest = d;
}

int fr_fps_x10(const FrameRate *f) {
    if (!f->vblanks) return 0;
    return (int)((unsigned long long)f->frames * 5994u / ((unsigned long long)f->vblanks * 10u));
}

int fr_mhz_from_loop_us(unsigned us) {
    return us ? (int)(333ull * FR_LOOP_US_AT_333 / us) : 0;
}
