/* Hand-drawn infiltration floors (docs/EDITOR_SPEC.md D11-D13, D41-D46): the generated table
 * src/gen/infil_gen.c is valid in the game (C path finder), every template is picked, the same seed
 * gives the same floor, the simulation runs and a bot wins on every template, and with an empty
 * table every floor is exactly the old maze. */
#include <stdlib.h>
#include "test.h"
#include "stealth_util.h"
#include "gen/infil_gen.h"

#define TPL_SEEDS 600

static StMap t_m, t_b;
static Sim t_S;
static uint16_t t_d[ST_TW * ST_TH], t_dk[ST_TW * ST_TH];

static uint32_t tseed(int i) { return 0x2545F491u * (uint32_t)(i + 3) + 101u; }

static uint32_t fnv(uint32_t h, const void *p, size_t n) {
    const uint8_t *b = p;
    while (n--) { h ^= *b++; h *= 16777619u; }
    return h;
}

static void use_generated(void) { st_tpl_use(st_tpl_gen, st_tpl_gen_count); }

static int fits(const StTpl *t, int lv, int mis) { return (t->levels >> lv & 1) && (t->missions >> mis & 1); }

static int is_main(StObjKind k, int mis) {
    return mis == MIS_CODES ? (k == OBJ_TERMINAL || k == OBJ_VAULT) : mis == MIS_RESCUE ? k == OBJ_HOSTAGE : k == OBJ_SERVER;
}

static int tbox_free(const StMap *m, float x, float y, float r) {
    float e = r * 0.99f;
    return !st_blocked(m, x - e, y - e) && !st_blocked(m, x + e, y - e) &&
           !st_blocked(m, x - e, y + e) && !st_blocked(m, x + e, y + e) && !st_blocked(m, x, y);
}

static int count_obj(const StMap *m, StObjKind k) {
    int n = 0;
    for (int i = 0; i < m->nobj; i++) n += m->obj[i].kind == k;
    return n;
}

/* the checks of D13 (and the proposals D43-D45) on a filled floor; returns the number of failures */
static int check_floor(const StMap *m, int lv, int mis) {
    int bad = 0, exits = 0, doors = 0, tx, ty;
    bad += m->level != lv;
    bad += (int)m->mission != mis;
    bad += m->ng < 1 || m->ng > ST_GUARDS_MAX || m->ncam < 1 || m->ncam > ST_CAMS_MAX || m->nobj > ST_OBJ_MAX;
    for (int y = 0; y < ST_TH; y++)
        for (int x = 0; x < ST_TW; x++) {
            uint8_t t = m->t[y][x];
            int k = ST_KIND(t);
            bad += k > ST_EXIT;
            bad += (t & ST_SEEN) != 0;                                   /* fog everywhere */
            bad += (t & ST_DARK) && k != ST_FLOOR;                       /* dark only on floor */
            if ((x == 0 || y == 0 || x == ST_TW - 1 || y == ST_TH - 1) && k != ST_WALL) bad++;
            exits += k == ST_EXIT;
            doors += k == ST_DOOR_LOCKED;
        }
    bad += exits != 1;
    if (!st_tile_of(m->start_x, m->start_y, &tx, &ty) || st_blocked(m, m->start_x, m->start_y)) return bad + 1;
    bad += (m->t[ty][tx] & ST_DARK) != 0;
    su_bfs(m, tx, ty, 1, t_d);                                           /* door open */
    su_bfs(m, tx, ty, 0, t_dk);                                          /* door shut */
    st_tile_of(m->exit_x, m->exit_y, &tx, &ty);
    bad += ST_KIND(m->t[ty][tx]) != ST_EXIT;
    bad += su_dist_at(t_d, m->exit_x, m->exit_y) == 0xFFFF;
    /* objectives: the mission's, one cache, a keycard exactly when there is a door, before it */
    int need_t = mis == MIS_CODES ? 3 : 0;
    bad += count_obj(m, OBJ_TERMINAL) != need_t;
    bad += count_obj(m, OBJ_VAULT) != (mis == MIS_CODES);
    bad += count_obj(m, OBJ_HOSTAGE) != (mis == MIS_RESCUE);
    bad += count_obj(m, OBJ_SERVER) != (mis == MIS_DATA);
    bad += count_obj(m, OBJ_CACHE) != 1;
    bad += count_obj(m, OBJ_KEYCARD) != (doors > 0);
    for (int i = 0; i < m->nobj; i++) {
        const StObjSpawn *o = &m->obj[i];
        bad += st_blocked(m, o->x, o->y);
        bad += su_dist_at(t_d, o->x, o->y) == 0xFFFF;
        if (o->kind == OBJ_KEYCARD) bad += su_dist_at(t_dk, o->x, o->y) == 0xFFFF;
        bad += su_d(o->x, o->y, m->start_x, m->start_y) < 48;
        bad += su_d(o->x, o->y, m->exit_x, m->exit_y) < 24;
        for (int j = i + 1; j < m->nobj; j++) bad += su_d(o->x, o->y, m->obj[j].x, m->obj[j].y) < 40;
    }
    /* guards: on floor, every waypoint reachable, patrols never see the start */
    for (int g = 0; g < m->ng; g++) {
        const StGuardSpawn *s = &m->g[g];
        bad += s->kind != AI_STREET_PUNK && s->kind != AI_GUNSLINGER;
        bad += s->nwp < 1 || s->nwp > ST_WAYPTS;
        bad += !tbox_free(m, s->x, s->y, 6);
        bad += su_dist_at(t_d, s->x, s->y) == 0xFFFF;
        for (int w = 0; w < s->nwp; w++) {
            bad += !tbox_free(m, s->wx[w], s->wy[w], 6);
            bad += su_dist_at(t_d, s->wx[w], s->wy[w]) == 0xFFFF;
            int v = (w + 1) % s->nwp;
            float ax = s->wx[w], ay = s->wy[w], bx = s->wx[v], by = s->wy[v];
            int n = (int)(su_d(ax, ay, bx, by) / 4) + 1;
            for (int j = 0; j <= n; j++) {
                float px = ax + (bx - ax) * (float)j / (float)n, py = ay + (by - ay) * (float)j / (float)n;
                if (su_d(px, py, m->start_x, m->start_y) <= 140 && st_los(m, px, py, m->start_x, m->start_y)) bad++;
            }
        }
    }
    /* cameras: on a wall face, looking into the floor, never at the start */
    for (int k = 0; k < m->ncam; k++) {
        const StCamSpawn *c = &m->cam[k];
        float fx = cosf(c->base), fy = sinf(c->base);
        bad += !st_blocked(m, c->x - fx * 6, c->y - fy * 6);
        bad += st_blocked(m, c->x + fx * 12, c->y + fy * 12);
        bad += st_blocked(m, c->x, c->y);
        bad += st_sees(m, c->x, c->y, c->base, 65 * SU_DEG, 150, m->start_x, m->start_y);
    }
    return bad;
}

/* ---------------- the table */

TEST(infil_generated_table_has_the_sample_levels) {
    EXPECT(st_tpl_gen_count >= 6);
    int n;
    const StTpl *t = st_tpl_table(&n);
    EXPECT(t == st_tpl_gen);
    EXPECT_EQ(n, st_tpl_gen_count);
    unsigned lv = 0, mis = 0;
    for (int i = 0; i < st_tpl_gen_count; i++) {
        lv |= st_tpl_gen[i].levels; mis |= st_tpl_gen[i].missions;
        EXPECT(st_tpl_gen[i].weight >= 1);
        EXPECT(st_tpl_gen[i].name && st_tpl_gen[i].name[0]);
        for (int y = 0; y < ST_TH; y++) EXPECT(st_tpl_gen[i].rows[y] && strlen(st_tpl_gen[i].rows[y]) == ST_TW);
    }
    EXPECT_EQ(lv, 7u);
    EXPECT_EQ(mis, 7u);
}

TEST(infil_every_template_passes_the_checks) {
    use_generated();
    int cases = 0;
    for (int i = 0; i < st_tpl_gen_count; i++)
        for (int lv = 0; lv < ST_LEVELS; lv++)
            for (int mis = 0; mis < 3; mis++) {
                if (!fits(&st_tpl_gen[i], lv, mis)) continue;
                st_tpl_fill(&t_m, &st_tpl_gen[i], lv, (StMission)mis);
                int bad = check_floor(&t_m, lv, mis);
                if (bad) printf("  template %s level %d mission %d: %d failed checks\n", st_tpl_gen[i].name, lv, mis, bad);
                EXPECT_EQ(bad, 0);
                cases++;
            }
    EXPECT(cases >= 6);
}

TEST(infil_fill_takes_tiles_spawns_and_the_floors_objectives) {
    EXPECT(st_tpl_gen_count > 0);
    if (st_tpl_gen_count <= 0) return;
    const StTpl *t = &st_tpl_gen[0];
    int lv = 0, mis = 0;
    while (!(t->levels >> lv & 1)) lv++;
    while (!(t->missions >> mis & 1)) mis++;
    memset(&t_m, 0xAB, sizeof(t_m));
    st_tpl_fill(&t_m, t, lv, (StMission)mis);
    static const char CH[] = "#.,DE";
    int bad = 0;
    for (int y = 0; y < ST_TH; y++)
        for (int x = 0; x < ST_TW; x++) {
            char c = t->rows[y][x];
            uint8_t want = c == '#' ? ST_WALL : c == '.' ? ST_FLOOR : c == ',' ? (ST_FLOOR | ST_DARK) : c == 'D' ? ST_DOOR_LOCKED : ST_EXIT;
            bad += !strchr(CH, c) || t_m.t[y][x] != want;
        }
    EXPECT_EQ(bad, 0);
    EXPECT(t_m.start_x == t->start_x && t_m.start_y == t->start_y && t_m.exit_x == t->exit_x && t_m.exit_y == t->exit_y);
    EXPECT_EQ(t_m.ng, t->ng);
    EXPECT_EQ(t_m.ncam, t->ncam);
    EXPECT(memcmp(t_m.g, t->g, sizeof(t->g[0]) * (size_t)t->ng) == 0);
    EXPECT(memcmp(t_m.cam, t->cam, sizeof(t->cam[0]) * (size_t)t->ncam) == 0);
    int kept = 0;
    for (int i = 0; i < t->nobj; i++)
        if (!is_main(t->obj[i].kind, 0) && !is_main(t->obj[i].kind, 1) && !is_main(t->obj[i].kind, 2)) kept++;
        else if (is_main(t->obj[i].kind, mis)) kept++;
    EXPECT_EQ(t_m.nobj, kept);
    for (int i = 0; i < t_m.nobj; i++) {
        int k = t_m.obj[i].kind;
        EXPECT(k == OBJ_KEYCARD || k == OBJ_CACHE || is_main((StObjKind)k, mis));
    }
    for (int i = t_m.ng; i < ST_GUARDS_MAX; i++) EXPECT_EQ(t_m.g[i].nwp, 0);   /* the rest is cleared */
}

/* ---------------- picking */

TEST(infil_mission_of_is_the_mission_st_generate_gives) {
    st_tpl_use(0, 0);
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < 60; i++) {
            st_generate(&t_m, tseed(i), lv);
            EXPECT_EQ(st_mission_of(tseed(i), lv), t_m.mission);
        }
    use_generated();
}

TEST(infil_templates_get_picked_for_every_level_and_mission) {
    use_generated();
    static int picked[64][ST_LEVELS][3];
    memset(picked, 0, sizeof(picked));
    int fitting = 0, used = 0, wrong = 0, differ = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < TPL_SEEDS; i++) {
            uint32_t seed = tseed(i);
            StMission mis = st_mission_of(seed, lv);
            int any = 0;
            for (int k = 0; k < st_tpl_gen_count; k++) any |= fits(&st_tpl_gen[k], lv, mis);
            int p = st_tpl_pick(seed, lv, mis);
            st_generate(&t_m, seed, lv);
            if (p < 0) {
                st_generate_maze(&t_b, seed, lv);
                differ += memcmp(&t_m, &t_b, sizeof(t_m)) != 0;
            } else {
                wrong += p >= st_tpl_gen_count || !fits(&st_tpl_gen[p], lv, mis);
                if (p < 64) picked[p][lv][mis]++;
                st_tpl_fill(&t_b, &st_tpl_gen[p], lv, mis);
                differ += memcmp(&t_m, &t_b, sizeof(t_m)) != 0;
                wrong += check_floor(&t_m, lv, (int)mis) != 0;
            }
            fitting += any; used += p >= 0;
            if (!any) wrong += p >= 0;
        }
    EXPECT_EQ(wrong, 0);
    EXPECT_EQ(differ, 0);
    /* every template for every level and mission it lists */
    for (int k = 0; k < st_tpl_gen_count && k < 64; k++)
        for (int lv = 0; lv < ST_LEVELS; lv++)
            for (int mis = 0; mis < 3; mis++)
                if (fits(&st_tpl_gen[k], lv, mis)) {
                    if (!picked[k][lv][mis]) printf("  never picked: %s level %d mission %d\n", st_tpl_gen[k].name, lv, mis);
                    EXPECT(picked[k][lv][mis] > 0);
                }
    /* ST_TPL_PCT of the floors that have a fitting template use one */
    EXPECT(fitting > 0);
    if (fitting > 0) {
        int pct = used * 100 / fitting;
        printf("  template floors: %d of %d fitting (%d %%), ST_TPL_PCT %d\n", used, fitting, pct, ST_TPL_PCT);
        EXPECT(pct >= ST_TPL_PCT - 8 && pct <= ST_TPL_PCT + 8);
    }
}

TEST(infil_pick_follows_the_weights) {
    /* a fake table: two templates for level 0 / data, weights 1 and 3 */
    static StTpl fake[2];
    memset(fake, 0, sizeof(fake));
    fake[0].levels = fake[1].levels = 1; fake[0].missions = fake[1].missions = 1u << MIS_DATA;
    fake[0].weight = 1; fake[1].weight = 3;
    st_tpl_use(fake, 2);
    int n[2] = {0, 0}, none = 0;
    for (int i = 0; i < 4000; i++) {
        int p = st_tpl_pick(tseed(i), 0, MIS_DATA);
        if (p < 0) none++; else n[p]++;
        EXPECT_EQ(st_tpl_pick(tseed(i), 1, MIS_DATA), -1);       /* wrong level */
        EXPECT_EQ(st_tpl_pick(tseed(i), 0, MIS_CODES), -1);      /* wrong mission */
    }
    EXPECT(n[0] > 0 && n[1] > 0);
    EXPECT(n[1] * 10 >= n[0] * 25 && n[1] * 10 <= n[0] * 35);    /* about 3 : 1 */
    EXPECT(none >= (100 - ST_TPL_PCT - 4) * 40 && none <= (100 - ST_TPL_PCT + 4) * 40);   /* 4000 floors */
    use_generated();
}

TEST(infil_same_seed_same_floor) {
    use_generated();
    int tpl = 0, other = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < 80; i++) {
            st_generate(&t_m, tseed(i), lv);
            st_generate(&t_b, tseed(i), lv);
            EXPECT(memcmp(&t_m, &t_b, sizeof(t_m)) == 0);
            tpl += st_tpl_pick(tseed(i), lv, t_m.mission) >= 0;
            st_generate(&t_b, tseed(i) + 1, lv);
            other += memcmp(t_m.t, t_b.t, sizeof(t_m.t)) != 0;
        }
    EXPECT(tpl > 0);
    EXPECT(other > 200);
}

/* ---------------- empty table = the old maze, byte for byte */

TEST(infil_empty_table_gives_exactly_the_old_maze) {
    st_tpl_use(0, 0);
    uint32_t h = 2166136261u;
    int differ = 0;
    for (int lv = 0; lv < ST_LEVELS; lv++)
        for (int i = 0; i < 64; i++) {
            uint32_t seed = 0x9E3779B9u * (uint32_t)(i + 1) + 17u;
            st_generate(&t_m, seed, lv);
            st_generate_maze(&t_b, seed, lv);
            differ += memcmp(&t_m, &t_b, sizeof(t_m)) != 0;
            EXPECT_EQ(st_tpl_pick(seed, lv, t_m.mission), -1);
            h = fnv(h, &t_m, sizeof(t_m));
        }
    EXPECT_EQ(differ, 0);
#ifdef __APPLE__
    /* recorded with the generator before templates existed (macOS libm; glibc rounds trig differently) */
    EXPECT_EQ(h, 0xA113DC7Eu);
#endif
    use_generated();
}

/* ---------------- the simulation on every template */

/* a passable tile next to a locked door, reachable with the door shut; 0 if there is no door */
static int door_front(const StMap *m, float *x, float *y) {
    int tx, ty;
    st_tile_of(m->start_x, m->start_y, &tx, &ty);
    su_bfs(m, tx, ty, 0, t_dk);
    for (int yy = 1; yy < ST_TH - 1; yy++)
        for (int xx = 1; xx < ST_TW - 1; xx++) {
            if (ST_KIND(m->t[yy][xx]) != ST_DOOR_LOCKED) continue;
            static const int d4[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
            for (int k = 0; k < 4; k++) {
                int nx = xx + d4[k][0], ny = yy + d4[k][1];
                if (t_dk[ny * ST_TW + nx] != 0xFFFF) { st_tile_center(nx, ny, x, y); return 1; }
            }
        }
    return 0;
}

/* a bot: keycard, door, the mission's objectives in order, exit; walks with st_path_dir, holds up */
static int bot_wins(Sim *S, int *frames) {
    StMap *m = &S->s.map;
    float tx[ST_OBJ_MAX + 4], ty[ST_OBJ_MAX + 4];
    int obj[ST_OBJ_MAX + 4], n = 0;
    for (int i = 0; i < m->nobj; i++)
        if (m->obj[i].kind == OBJ_KEYCARD) { tx[n] = m->obj[i].x; ty[n] = m->obj[i].y; obj[n++] = i; }
    float dx0, dy0;
    if (door_front(m, &dx0, &dy0)) { tx[n] = dx0; ty[n] = dy0; obj[n++] = -1; }
    for (int pass = 0; pass < 2; pass++)          /* terminals before the vault */
        for (int i = 0; i < m->nobj; i++) {
            StObjKind k = m->obj[i].kind;
            if (k == OBJ_KEYCARD || k == OBJ_CACHE) continue;
            if ((pass == 0) != (k != OBJ_VAULT)) continue;
            tx[n] = m->obj[i].x; ty[n] = m->obj[i].y; obj[n++] = i;
        }
    tx[n] = m->exit_x; ty[n] = m->exit_y; obj[n++] = -1;
    float px = m->start_x, py = m->start_y;
    int cur = 0, f;
    for (f = 0; f < 30000 && S->s.phase == ST_PLAYING && cur < n; f++) {
        float d = su_d(px, py, tx[cur], ty[cur]);
        int at = obj[cur] >= 0 ? d <= 18 : d <= 3;
        if (at && obj[cur] >= 0) {
            st_interact(&S->s, px, py, 1, &S->ev);
            if (S->s.obj[obj[cur]].done) cur++;
        } else if (at) {
            if (cur < n - 1) cur++;
        } else {
            float dx, dy;
            if (d < 1.5f) { px = tx[cur]; py = ty[cur]; }
            else if (st_path_dir(m, px, py, tx[cur], ty[cur], &dx, &dy)) st_move(m, &px, &py, dx * 1.5f, dy * 1.5f, 6);
        }
        su_place(S, px, py);
        su_frame(S, 1.0f, 0);
    }
    *frames = f;
    return S->s.phase == ST_WON;
}

TEST(infil_simulation_runs_on_every_template_and_a_bot_wins) {
    use_generated();
    int cases = 0;
    for (int i = 0; i < st_tpl_gen_count; i++)
        for (int lv = 0; lv < ST_LEVELS; lv++)
            for (int mis = 0; mis < 3; mis++) {
                if (!fits(&st_tpl_gen[i], lv, mis)) continue;
                cases++;
                /* standing at the start for 15 s: nobody notices, every patrol walks (S3) */
                memset(&t_S, 0, sizeof(t_S));
                st_tpl_fill(&t_S.s.map, &st_tpl_gen[i], lv, (StMission)mis);
                su_setup(&t_S, 7u + (uint32_t)i);
                float far[ST_GUARDS_MAX] = {0};
                int walls = 0;
                for (int f = 0; f < 900; f++) {
                    su_frame(&t_S, 0.3f, 0);
                    for (int g = 0; g < t_S.s.map.ng; g++) {
                        const Actor *a = &t_S.c.a[t_S.s.g[g].actor];
                        float d = su_d(a->x, a->y, t_S.s.map.g[g].x, t_S.s.map.g[g].y);
                        if (d > far[g]) far[g] = d;
                        walls += !tbox_free(&t_S.s.map, a->x, a->y, 5.9f) || a->x != a->x;
                    }
                }
                EXPECT_EQ(t_S.all & (STE_SUSPICIOUS | STE_SPOTTED | STE_ALARM), 0);
                EXPECT_EQ(walls, 0);
                for (int g = 0; g < t_S.s.map.ng; g++) { EXPECT(far[g] > 30); EXPECT_EQ(t_S.s.g[g].st, GS_PATROL); }
                /* the bot plays it through (guards cannot hurt in this stand-in) */
                memset(&t_S, 0, sizeof(t_S));
                st_tpl_fill(&t_S.s.map, &st_tpl_gen[i], lv, (StMission)mis);
                su_setup(&t_S, 11u + (uint32_t)i);
                int frames = 0, won = bot_wins(&t_S, &frames);
                if (!won) printf("  bot did not win %s level %d mission %d (%d frames)\n", st_tpl_gen[i].name, lv, mis, frames);
                EXPECT(won);
                walls = 0;
                for (int g = 0; g < t_S.s.map.ng; g++) {
                    const Actor *a = &t_S.c.a[t_S.s.g[g].actor];
                    walls += !tbox_free(&t_S.s.map, a->x, a->y, 5.9f) || a->x != a->x;
                }
                EXPECT_EQ(walls, 0);
            }
    EXPECT(cases >= 6);
}
