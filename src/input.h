/* PSP buttons -> combat Intent (docs/COMBAT_SPEC.md 3.1, 3.2).
 * Pure C, no PSP headers: unit-tested on the PC. The button bits equal the PSP's PSP_CTRL_*
 * values; main.c checks that at compile time.
 *
 * L+R together is Overdrive. So that this never costs a parry, L starts the guard at once;
 * if R follows within 4 frames the input layer sends Overdrive and the combat core cancels
 * the fresh guard without a whiff (combat.c). R alone (lock-on) waits 4 frames for an L. */
#ifndef INPUT_H
#define INPUT_H
#include <stdint.h>
#include "combat/combat.h"

enum {
    PAD_SELECT = 0x0001, PAD_START = 0x0008,
    PAD_UP = 0x0010, PAD_RIGHT = 0x0020, PAD_DOWN = 0x0040, PAD_LEFT = 0x0080,
    PAD_L = 0x0100, PAD_R = 0x0200,
    PAD_TRIANGLE = 0x1000, PAD_CIRCLE = 0x2000, PAD_CROSS = 0x4000, PAD_SQUARE = 0x8000,
};

#define INPUT_DEADZONE   0.30f
#define INPUT_CHORD      4      /* frames in which L and R count as pressed together */
#define INPUT_HACK_HOLD  12     /* up held this long opens the hack choice (spec 3.1) */
#define INPUT_HACKS      3

typedef struct {
    int l_age, r_age;           /* frames since L / R went down, 0 = up */
    int chord_used;             /* this L+R hold already fired Overdrive */
    int lock_sent;              /* this R hold already asked for a lock */
    int up_age;                 /* frames up is held, 0 = up */
    int hack_menu;              /* up held 12 frames: left / right pick the hack (V24) */
    int hack_sel;               /* 0..2: hack 1-3, uploaded by the next tap */
} InputState;

typedef struct {
    Intent intent;              /* goes to combat_step */
    int lock;                   /* R alone: toggle lock-on */
    int pause, map;             /* Start, Select */
} PadOut;

void   input_init(InputState *s);
/* the hack a tap of up uploads now (HackId) */
int    input_hack(const InputState *s);
/* held/pressed: button masks; lx, ly: analog stick 0..255, 128 = centre;
 * cam_yaw_deg turns the stick so "up" is up on the screen */
PadOut input_map(InputState *s, unsigned held, unsigned pressed, int lx, int ly, float cam_yaw_deg);

#endif
