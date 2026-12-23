/* Room dressing layout (B19, A26). Pure: a room and its seed give the same props every time. */
#include <stddef.h>
#include <string.h>
#include "game/decor.h"

#define WALL_FAR_H   16.0f   /* = WALL_FAR of draw_run.c: neon signs sit on top of the far walls */
#define STEP         46.0f   /* spacing of the street props along a wall, E */

typedef struct { const char *name; float half; uint8_t anim; } Kind;   /* half: footprint half width, E */
static const Kind k_street[] = {
    { "prop_crate_a", 11, 0 }, { "prop_crate_b", 11, 0 }, { "prop_barrel", 9, 0 }, { "prop_dumpster", 22, 0 },
    { "prop_vending", 11, 0 }, { "prop_ac_unit", 11, 0 }, { "prop_streetlamp", 6, 0 },
    { "prop_blackmarket_crate", 22, 0 },
};
#define NSTREET ((int)(sizeof(k_street) / sizeof(k_street[0])))
static const char *const k_neon[] = { "neon_sign_a", "neon_sign_b", "neon_sign_c", "neon_sign_d", "neon_sign_e", "neon_sign_f" };
static const char *const k_stack[] = { "prop_crate_a", "prop_crate_b", "prop_barrel", "prop_crate_a" };

static uint32_t next(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s >> 8; }

typedef struct { DecorItem *out; int n, max; } Out;
static void add(Out *o, const char *name, float x, float y, float h, int npc, int anim) {
    if (o->n >= o->max) return;
    DecorItem *d = &o->out[o->n++];
    d->name = name; d->x = x; d->y = y; d->h = h; d->npc = (uint8_t)npc; d->anim = (uint8_t)anim;
}

static int in_door(const Room *r, float x, float half) {
    for (int g = 0; g < r->ndoors; g++)
        if (r->door[g].wall == WALL_YNEG) {
            float dx = x - (float)r->door[g].pos;
            if (dx < 0) dx = -dx;
            if (dx <= RUN_DOOR_HALF + 8 + half) return 1;
        }
    return 0;
}

int decor_layout(const Room *r, DecorItem *out, int max) {
    Out o = { out, 0, max };
    uint32_t s = r->seed * 2654435761u + 0x9E3779B9u;
    float hw = (float)r->hw, hh = (float)r->hh;

    /* pillars: a stack of crates and a barrel over the whole 32 x 32 E collision footprint */
    for (int p = 0; p < r->npillars; p++) {
        float px = r->pillar[p].x, py = r->pillar[p].y;
        int rot = (int)(next(&s) % 4);
        static const float k_off[4][2] = { { -7, -7 }, { 7, -7 }, { -7, 7 }, { 7, 7 } };
        for (int k = 0; k < 4; k++) add(&o, k_stack[(k + rot) % 4], px + k_off[k][0], py + k_off[k][1], 0, 0, 0);
    }

    /* the shop: the merchant behind his stand, a lantern either side */
    /* the shop: the stand, the merchant beside it (behind it the stand's picture hid him) */
    if (r->type == ROOM_SHOP) {
        add(&o, "prop_merchant_stand", 0, -30, 0, 0, 0);
        add(&o, "npc_merchant", 32, -30, 0, 1, 0);
    }
    /* B21 (R94): the vendors the same way: their prop where the stand is, the NPC beside it */
    if (r->type == ROOM_CLINIC) {
        add(&o, "prop_cyberdoc_chair", 0, -30, 0, 0, 0);
        add(&o, "npc_cyberdoc", 32, -30, 0, 1, 0);
    } else if (r->type == ROOM_WEAPONS) {
        add(&o, "prop_weapon_rack", 0, -34, 0, 0, 0);
        add(&o, "npc_merchant", 32, -30, 0, 1, 0);
    } else if (r->type == ROOM_BLACKMARKET) {
        add(&o, "prop_blackmarket_crate", 0, -30, 0, 0, 0);
        add(&o, "prop_crate_b", -30, -38, 0, 0, 0);
        add(&o, "npc_fixer", 32, -30, 0, 1, 0);
    }

    /* D27: a template's props replace the generated dressing below (street, lanterns, signs) */
    const RoomTemplate *t = runmap_template(r->tpl);
    if (t && t->nprops) {
        for (int k = 0; k < t->nprops; k++) {
            const RoomTplProp *p = &t->prop[k];
            add(&o, p->sprite, (float)p->x, (float)p->y, (float)p->h, 0, strcmp(p->sprite, "prop_lantern") == 0);
        }
        return o.n;
    }

    /* the street behind the far wall (-y): props between the doors, one ramen stall at most */
    float yb = -hh - DECOR_WALL_T - DECOR_OUT_GAP;
    int ramen = (int)(next(&s) % 2);
    for (float x = -hw + 24 + (float)(next(&s) % 16); x < hw - 20; x += STEP) {
        if (ramen && !in_door(r, x + 30, 44) && x + 30 < hw - 20) {
            add(&o, "prop_ramen_stall", x + 30, yb - 6, 0, 0, 0);
            ramen = 0;
            x += 70;
            continue;
        }
        const Kind *k = &k_street[next(&s) % NSTREET];
        if (in_door(r, x, k->half)) continue;
        add(&o, k->name, x, yb, 0, 0, k->anim);
    }
    /* the side street behind the far wall (-x): no doors there */
    float xb = -hw - DECOR_WALL_T - DECOR_OUT_GAP;
    for (float y = -hh + 30 + (float)(next(&s) % 16); y < hh - 20; y += STEP) {
        const Kind *k = &k_street[next(&s) % NSTREET];
        add(&o, k->name, xb, y, 0, 0, k->anim);
    }

    /* paper lanterns hang in pairs on a wire above the far wall (below its top the wall hides them), never on the floor */
    for (int t = 0, pairs = 2; t < 12 && pairs > 0; t++) {
        float x = -hw + 30 + (float)(next(&s) % (uint32_t)(2 * hw - 80 > 1 ? 2 * hw - 80 : 1));
        if (in_door(r, x, 20) || in_door(r, x + 18, 6)) continue;
        add(&o, "prop_lantern", x, -hh - DECOR_WALL_T - 1, WALL_FAR_H + 6, 0, 1);
        add(&o, "prop_lantern", x + 18, -hh - DECOR_WALL_T - 1, WALL_FAR_H + 6, 0, 1);
        pairs--;
    }

    /* neon signs on top of the far wall, clear of the doors */
    int signs = 1 + (int)(next(&s) % 2);
    for (int t = 0; t < 12 && signs > 0; t++) {
        float x = -hw + 30 + (float)(next(&s) % (uint32_t)(2 * hw - 60 > 1 ? 2 * hw - 60 : 1));
        if (in_door(r, x, 24)) continue;
        add(&o, k_neon[next(&s) % 6], x, -hh - DECOR_WALL_T - 1, WALL_FAR_H, 0, 0);
        signs--;
    }
    return o.n;
}
