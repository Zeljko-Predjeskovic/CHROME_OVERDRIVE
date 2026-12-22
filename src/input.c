#include <math.h>
#include "input.h"

void input_init(InputState *s) {
    s->l_age = s->r_age = s->chord_used = s->lock_sent = 0;
    s->up_age = s->hack_menu = s->hack_sel = 0;
}

int input_hack(const InputState *s) { return HACK_WEAPON_BLOCK + s->hack_sel; }

PadOut input_map(InputState *s, unsigned held, unsigned pressed, int lx, int ly, float cam_yaw_deg) {
    PadOut o = { { 0, 0, 0, 0, 0, 0 }, 0, 0, 0 };
    int prev_r = s->r_age;
    s->l_age = (held & PAD_L) ? s->l_age + 1 : 0;
    s->r_age = (held & PAD_R) ? s->r_age + 1 : 0;

    /* L+R: the second of the two going down within the chord window fires Overdrive once */
    int chord = 0;
    if (!s->chord_used &&
        (((pressed & PAD_R) && s->l_age >= 1 && s->l_age <= INPUT_CHORD) ||
         ((pressed & PAD_L) && s->r_age >= 1 && s->r_age <= INPUT_CHORD))) {
        chord = 1;
        s->chord_used = 1;
    }

    /* R alone: lock once the chord window has passed, or on release of a quick tap */
    if (!s->chord_used && !s->lock_sent) {
        if (((held & PAD_R) && s->r_age > INPUT_CHORD) || (!(held & PAD_R) && prev_r > 0)) {
            o.lock = 1;
            s->lock_sent = 1;
        }
    }
    if (!(held & PAD_R)) s->lock_sent = 0;
    if (!(held & (PAD_L | PAD_R))) s->chord_used = 0;

    static const struct { unsigned pad; uint16_t in; } k_map[] = {
        { PAD_SQUARE, IN_LIGHT }, { PAD_TRIANGLE, IN_HEAVY }, { PAD_CROSS, IN_DASH },
        { PAD_CIRCLE, IN_SHOOT }, { PAD_DOWN, IN_SWITCH },
    };
    for (unsigned i = 0; i < sizeof(k_map) / sizeof(k_map[0]); i++) {
        if (held & k_map[i].pad) o.intent.held |= k_map[i].in;
        if (pressed & k_map[i].pad) o.intent.pressed |= k_map[i].in;
    }
    if ((held & PAD_L) && !s->chord_used) o.intent.held |= IN_GUARD;
    if ((pressed & PAD_L) && !chord) o.intent.pressed |= IN_GUARD;
    if (chord) o.intent.pressed |= IN_OVERDRIVE;

    /* quickhack (3.1, V24): a tap of up uploads the chosen hack when it is let go; held 12 frames
     * it opens the choice, left / right pick hack 1-3, letting go uploads the pick */
    if (held & PAD_UP) {
        o.intent.held |= IN_HACK;
        if (++s->up_age >= INPUT_HACK_HOLD) s->hack_menu = 1;
        if (s->hack_menu && (pressed & PAD_RIGHT)) s->hack_sel = (s->hack_sel + 1) % INPUT_HACKS;
        if (s->hack_menu && (pressed & PAD_LEFT)) s->hack_sel = (s->hack_sel + INPUT_HACKS - 1) % INPUT_HACKS;
    } else {
        if (s->up_age > 0) o.intent.pressed |= IN_HACK;
        s->up_age = s->hack_menu = 0;
        /* B16, V55: left is cyberware 1 (3.1) whenever up is not held (V24 lends it to the hack choice) */
        if (held & PAD_LEFT) o.intent.held |= IN_CYBER;
        if (pressed & PAD_LEFT) o.intent.pressed |= IN_CYBER;
    }
    o.intent.hack = (uint8_t)input_hack(s);
    o.pause = (pressed & PAD_START) != 0;
    o.map = (pressed & PAD_SELECT) != 0;

    /* stick: dead zone, at most length 1, turned into the world by the camera yaw */
    float sx = (float)(lx - 128) / 127.0f, sy = (float)(ly - 128) / 127.0f;
    float len = sqrtf(sx * sx + sy * sy);
    if (len < INPUT_DEADZONE) return o;
    if (len > 1.0f) { sx /= len; sy /= len; }
    float a = cam_yaw_deg * 3.14159265f / 180.0f, c = cosf(a), sn = sinf(a);
    o.intent.mx = sx * c + sy * sn;
    o.intent.my = -sx * sn + sy * c;
    return o;
}
