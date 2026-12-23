/* Room dressing layout (src/game/decor.c, B19 / A26): props never block, never cover the arena. */
#include <math.h>
#include <string.h>
#include "test.h"
#include "game/decor.h"

static void room(Room *r, RoomType t, int hw, int hh) {
    memset(r, 0, sizeof(*r));
    r->type = (uint8_t)t; r->hw = (int16_t)hw; r->hh = (int16_t)hh; r->seed = 12345u;
    r->tpl = RUN_TPL_NONE;                       /* a random room: the generated dressing */
}

/* EDITOR_SPEC D27: a template's own props may stand anywhere it put them */
static int tpl_prop(const Room *r, const DecorItem *d) {
    const RoomTemplate *t = runmap_template(r->tpl);
    for (int k = 0; t && k < t->nprops; k++)
        if (strcmp(t->prop[k].sprite, d->name) == 0 && d->x == (float)t->prop[k].x && d->y == (float)t->prop[k].y) return 1;
    return 0;
}

static int inside_walls(const Room *r, const DecorItem *d) {
    return fabsf(d->x) <= r->hw + DECOR_WALL_T && fabsf(d->y) <= r->hh + DECOR_WALL_T;
}

static int count(const DecorItem *d, int n, const char *name) {
    int k = 0;
    for (int i = 0; i < n; i++) k += strcmp(d[i].name, name) == 0;
    return k;
}

TEST(decor_street_props_stand_behind_the_far_walls_only) {
    RunMap m;
    for (uint32_t seed = 1; seed < 40; seed++) {
        runmap_generate(&m, seed);
        for (int i = 0; i < m.nrooms; i++) {
            const Room *r = &m.room[i];
            DecorItem d[DECOR_MAX];
            int n = decor_layout(r, d, DECOR_MAX);
            EXPECT(n > 4);
            for (int k = 0; k < n; k++) {
                EXPECT(d[k].name && d[k].name[0]);
                if (inside_walls(r, &d[k]) || tpl_prop(r, &d[k])) continue;   /* pillar stacks and the shop: below */
                /* outside: behind -x or -y, never on the camera side (+x, +y) */
                EXPECT(d[k].x < -r->hw - DECOR_WALL_T || d[k].y < -r->hh - DECOR_WALL_T);
                EXPECT(d[k].x <= r->hw + DECOR_WALL_T && d[k].y <= r->hh + DECOR_WALL_T);
                /* no prop in front of a door on the far wall */
                for (int g = 0; g < r->ndoors; g++)
                    if (r->door[g].wall == WALL_YNEG && d[k].y < -r->hh - DECOR_WALL_T)
                        EXPECT(fabsf(d[k].x - r->door[g].pos) > RUN_DOOR_HALF + 8);
            }
        }
    }
}

TEST(decor_inside_the_arena_only_pillar_stacks_and_the_merchant) {
    RunMap m;
    runmap_generate(&m, 7);
    for (int i = 0; i < m.nrooms; i++) {
        const Room *r = &m.room[i];
        DecorItem d[DECOR_MAX];
        int n = decor_layout(r, d, DECOR_MAX);
        int stacked = 0;
        for (int k = 0; k < n; k++) {
            if (!inside_walls(r, &d[k]) || tpl_prop(r, &d[k])) continue;
            int on_pillar = 0;
            for (int p = 0; p < r->npillars; p++)
                on_pillar |= fabsf(d[k].x - r->pillar[p].x) <= RUN_PILLAR_HALF && fabsf(d[k].y - r->pillar[p].y) <= RUN_PILLAR_HALF;
            int shop = runmap_peaceful(r->type) && fabsf(d[k].x) <= 40 && d[k].y <= -20 && d[k].y >= -60;   /* B21: vendors too */
            EXPECT(on_pillar || shop);
            stacked += on_pillar;
        }
        EXPECT(stacked >= 3 * r->npillars);   /* every pillar is dressed, the whole footprint */
    }
}

TEST(decor_shop_has_the_merchant_beside_his_stand) {
    Room r;
    room(&r, ROOM_SHOP, 180, 160);
    DecorItem d[DECOR_MAX];
    int n = decor_layout(&r, d, DECOR_MAX);
    int npc = -1, stand = -1;
    for (int k = 0; k < n; k++) {
        if (d[k].npc && strcmp(d[k].name, "npc_merchant") == 0) npc = k;
        if (strcmp(d[k].name, "prop_merchant_stand") == 0) stand = k;
    }
    EXPECT(npc >= 0 && stand >= 0);
    /* B19: beside the stand (behind it the stand's picture hid him), on the floor */
    if (npc >= 0 && stand >= 0) {
        float dx = fabsf(d[npc].x - d[stand].x);
        EXPECT(dx >= 24 && dx <= 48);
        EXPECT(d[npc].h == 0);
    }
    Room c;
    room(&c, ROOM_COMBAT, 180, 160);
    n = decor_layout(&c, d, DECOR_MAX);
    EXPECT_EQ(count(d, n, "prop_merchant_stand"), 0);
    for (int k = 0; k < n; k++) EXPECT(!d[k].npc);
}

TEST(decor_is_the_same_for_the_same_room_and_varies_between_rooms) {
    Room a, b;
    room(&a, ROOM_COMBAT, 200, 170);
    room(&b, ROOM_COMBAT, 200, 170);
    b.seed = 999u;
    DecorItem da[DECOR_MAX], db[DECOR_MAX], da2[DECOR_MAX];
    int na = decor_layout(&a, da, DECOR_MAX), na2 = decor_layout(&a, da2, DECOR_MAX);
    int nb = decor_layout(&b, db, DECOR_MAX);
    EXPECT_EQ(na, na2);
    int same = 1, diff = na != nb;
    for (int k = 0; k < na && k < na2; k++) same &= strcmp(da[k].name, da2[k].name) == 0 && da[k].x == da2[k].x;
    for (int k = 0; k < na && k < nb; k++) diff |= strcmp(da[k].name, db[k].name) != 0;
    EXPECT(same);
    EXPECT(diff);
    EXPECT(count(da, na, "neon_sign_a") + count(da, na, "neon_sign_b") + count(da, na, "neon_sign_c") +
           count(da, na, "neon_sign_d") + count(da, na, "neon_sign_e") + count(da, na, "neon_sign_f") >= 1);
}

TEST(decor_respects_max) {
    Room r;
    room(&r, ROOM_SHOP, 230, 230);
    r.npillars = 2; r.pillar[0].x = -80; r.pillar[0].y = 60; r.pillar[1].x = 90; r.pillar[1].y = -70;
    DecorItem d[DECOR_MAX + 1];
    d[5].name = "sentinel";
    EXPECT(decor_layout(&r, d, 5) <= 5);
    EXPECT(strcmp(d[5].name, "sentinel") == 0);
    EXPECT(decor_layout(&r, d, DECOR_MAX) <= DECOR_MAX);
}

TEST(decor_lanterns_hang_never_stand_on_the_floor) {
    RunMap m;
    int lanterns = 0;
    for (uint32_t seed = 1; seed < 40; seed++) {
        runmap_generate(&m, seed);
        for (int i = 0; i < m.nrooms; i++) {
            DecorItem d[DECOR_MAX];
            int n = decor_layout(&m.room[i], d, DECOR_MAX);
            for (int k = 0; k < n; k++)
                if (strcmp(d[k].name, "prop_lantern") == 0) { lanterns++; EXPECT(d[k].h > 8); }
        }
    }
    EXPECT(lanterns > 10);
}

/* B21 (R94): each vendor stands beside its own prop like the merchant; the pictures exist */
static int prop_file(const char *name, int npc) {
    char path[96];
    snprintf(path, sizeof(path), npc ? "assets/fix/prop/%s_s.png" : "assets/fix/prop/%s.png", name);
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != 0;
}
TEST(decor_vendors_stand_beside_their_props) {
    static const struct { RoomType t; const char *npc, *prop; } k[3] = {
        { ROOM_CLINIC, "npc_cyberdoc", "prop_cyberdoc_chair" },
        { ROOM_WEAPONS, "npc_merchant", "prop_weapon_rack" },
        { ROOM_BLACKMARKET, "npc_fixer", "prop_blackmarket_crate" },
    };
    for (int i = 0; i < 3; i++) {
        Room r;
        room(&r, k[i].t, 170, 150);
        DecorItem d[DECOR_MAX];
        int n = decor_layout(&r, d, DECOR_MAX), npc = -1, prop = -1, npcs = 0;
        for (int j = 0; j < n; j++) {
            if (d[j].npc) { npcs++; if (strcmp(d[j].name, k[i].npc) == 0) npc = j; }
            if (strcmp(d[j].name, k[i].prop) == 0 && prop < 0 && fabsf(d[j].x) <= 40) prop = j;
        }
        EXPECT_EQ(npcs, 1);
        EXPECT(npc >= 0 && prop >= 0);
        if (npc >= 0 && prop >= 0) {
            float dx = fabsf(d[npc].x - d[prop].x);
            EXPECT(dx >= 24 && dx <= 48);
            EXPECT(d[npc].h == 0);
            EXPECT(fabsf(d[npc].x) <= 40 && d[npc].y <= -20 && d[npc].y >= -60);   /* where X reaches him */
        }
        EXPECT(prop_file(k[i].npc, 1));
        EXPECT(prop_file(k[i].prop, 0));
        EXPECT_EQ(count(d, n, "prop_merchant_stand"), 0);
    }
}
