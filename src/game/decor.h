/* Room dressing (B19, A26): where the prop and NPC sprites of a run room stand. Pure C, no PSP
 * calls, host-tested in tests/test_decor.c; drawn by draw_run.c through draw_sprites_prop.
 * Nothing here collides: pillars keep their 32 x 32 E collision and are only dressed as a stack
 * of crates inside that footprint; the street props stand outside the far walls (-x, -y), never
 * between the camera and the arena and never in a door gap. A room built from a template
 * (EDITOR_SPEC D8, D27) gets the template's props instead of the street, lanterns and signs. */
#ifndef GAME_DECOR_H
#define GAME_DECOR_H
#include "run/runmap.h"

#define DECOR_MAX      64       /* 8 pillar stacks (32) + a vendor (3) + a template's props (16) */
#define DECOR_WALL_T   8.0f     /* = WALL_T of draw_run.c */
#define DECOR_OUT_GAP  12.0f    /* street props stand this far behind the outer wall face */

typedef struct {
    const char *name;   /* pak sprite (PAK_DIR_NONE), or an NPC prefix when npc = 1 */
    float x, y, h;      /* world point the sprite's anchor sits on; h = height above the floor */
    uint8_t npc;        /* 1 = animated NPC (npc_<name>, direction s) */
    uint8_t anim;       /* 1 = 2-frame prop animation (lantern) */
} DecorItem;

/* fills out (at most max), returns the count; the same room always gives the same layout */
int decor_layout(const Room *r, DecorItem *out, int max);
#endif
