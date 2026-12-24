/* Dialogue engine (CITY_SPEC C15, C16) on a small test table: start nodes by condition, typing
 * (2 characters a frame, X completes), node and choice effects, choices hidden by `if`, the job
 * card (X accepts, O declines), O and choice-less nodes end the talk, vendors and the job board,
 * every condition and effect; then the generated cast (C38) and its changing conversations. */
#include <string.h>
#include "test.h"
#include "game/game.h"
#include "gen/flags_gen.h"
#include "gen/jobs_gen.h"
#include "gen/dialogue_gen.h"

static const CityOp k_top[] = {
    { EF_FLAG_SET, FLG_MET_GLITCH, 0 },          /* 0  greet do */
    { CO_JOB_NONE, 0, 0 },                       /* 1  "Work?" if */
    { CO_FLAG, FLG_TOWER_PASS, 0 },              /* 2  "Secret" if */
    { EF_JOB_OFFER, 0, 0 },                      /* 3  work do */
    { EF_JOB_ACCEPT, 0, 0 },                     /* 4  "Yes" do */
    { EF_REP, FAC_FIXERS, 5 },                   /* 5 */
    { EF_DATA, 0, 10 },                          /* 6  secret do */
    { EF_CREDITS, 0, 7 },                        /* 7 */
    { EF_TIME, 0, 30 },                          /* 8 */
    { EF_SHARD, 3, 0 },                          /* 9 */
    { EF_OPEN_VENDOR, CITY_VENDOR_CLINIC, 0 },   /* 10 "Clinic" do */
    { EF_OPEN_JOBBOARD, 0, 0 },                  /* 11 "Board" do */
    { CO_FLAG, FLG_MET_GLITCH, 0 },              /* 12 s.again if */
};
static const DlgChoiceDef k_tch[] = {
    { "Work?", 1, { 1, 1 }, { 0, 0 } },
    { "Shop", 3, { 0, 0 }, { 0, 0 } },
    { "Secret", 2, { 2, 1 }, { 0, 0 } },
    { "Bye", -1, { 0, 0 }, { 0, 0 } },
    { "Yes", -1, { 0, 0 }, { 4, 2 } },
    { "No", -1, { 0, 0 }, { 0, 0 } },
    { "Clinic", -1, { 0, 0 }, { 10, 1 } },
    { "Board", -1, { 0, 0 }, { 11, 1 } },
};
static const DlgNodeDef k_tnode[] = {
    { "Hello there friend.", { 0, 0 }, { 0, 1 }, 0, 4 },   /* t.greet */
    { "Job.", { 0, 0 }, { 3, 1 }, 4, 2 },                  /* t.work */
    { "Secret.", { 0, 0 }, { 6, 4 }, 0, 0 },               /* t.secret */
    { "Shop.", { 0, 0 }, { 0, 0 }, 6, 2 },                 /* t.shop */
    { "Again.", { 12, 1 }, { 0, 0 }, 0, 0 },               /* s.again */
    { "First.", { 0, 0 }, { 0, 0 }, 0, 0 },                /* s.first */
};
static const uint8_t k_tstart[] = { 0, 0, 1 };
static const DlgDef k_tdlg[] = {
    { "t", "TESTER", "portrait_t", FAC_FIXERS, 1, 0, 0, 4 },
    { "s", "S", NULL, FAC_STREET, 2, 1, 4, 2 },
};
static const DlgTable k_tt = { k_tdlg, 2, k_tnode, k_tch, k_tstart, k_top };
static const CityOp k_tjop[] = { { 0, 0, 0 } };
static const JobDef k_tjob[] = {
    { "tj", "TEST JOB", "Do the test.", JG_NPC, "t", JOB_RUN, 1, 0, 0, "x", 10, 0, { 0, 0, 0, 0 }, -1, { 0, 0 }, 0, 0, 24 },
};
static const JobTable k_tjt = { k_tjob, 1, k_tjop };

static Game s_dg;
static CityWorld *dw(void) { return &s_dg.run.meta.city; }
static void dreset(void) {
    memset(&s_dg, 0, sizeof(s_dg));
    meta_fresh(&s_dg.run.meta);
    dlg_use_table(&k_tt);
    jobs_use_table(&k_tjt);
}
static void dpress(unsigned b) { dlg_update(&s_dg, b); }
static void dtyped(void) { while (dlg_typing(&s_dg)) dpress(0); }

TEST(dlg_unknown_id_does_not_start) {
    dreset();
    EXPECT_EQ(dlg_start(&s_dg, "nope", -1), 0);
    EXPECT(!dlg_active(&s_dg));
    EXPECT_EQ(dlg_find("t"), 0);
    EXPECT_EQ(dlg_find("s"), 1);
    EXPECT_EQ(dlg_find(NULL), -1);
}

TEST(dlg_start_takes_the_first_start_node_whose_if_holds) {
    dreset();
    EXPECT_EQ(dlg_start(&s_dg, "s", 7), 1);
    EXPECT(dlg_active(&s_dg));
    EXPECT_EQ(s_dg.city.dlg.node, 1);
    EXPECT_EQ(s_dg.city.dlg.ent, 7);
    EXPECT(strcmp(dlg_node(&s_dg)->text, "First.") == 0);
    EXPECT(strcmp(dlg_def(&s_dg)->speaker, "S") == 0);
    world_flag_put(dw(), FLG_MET_GLITCH, 1);
    dlg_start(&s_dg, "s", -1);
    EXPECT_EQ(s_dg.city.dlg.node, 0);
}

TEST(dlg_text_types_two_characters_a_frame_and_x_completes) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    EXPECT_EQ(s_dg.city.dlg.typed, 0);
    EXPECT(dlg_typing(&s_dg));
    dpress(0);
    EXPECT_EQ(s_dg.city.dlg.typed, 2);
    dpress(0);
    EXPECT_EQ(s_dg.city.dlg.typed, 4);
    dpress(PAD_DOWN);                                    /* no choice moves while typing */
    EXPECT_EQ(s_dg.city.dlg.sel, 0);
    dpress(PAD_CROSS);                                   /* X completes, does not pick */
    EXPECT_EQ(s_dg.city.dlg.typed, (int)strlen("Hello there friend."));
    EXPECT(!dlg_typing(&s_dg));
    EXPECT_EQ(s_dg.city.dlg.node, 0);
    EXPECT(dlg_active(&s_dg));
}

TEST(dlg_node_effects_run_when_the_node_opens) {
    dreset();
    EXPECT(!world_flag_get(dw(), FLG_MET_GLITCH));
    dlg_start(&s_dg, "t", -1);
    EXPECT(world_flag_get(dw(), FLG_MET_GLITCH));
    EXPECT(s_dg.run.meta_dirty);
}

TEST(dlg_choices_whose_if_fails_are_hidden) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    EXPECT_EQ(s_dg.city.dlg.nvis, 3);                    /* Work?, Shop, Bye */
    EXPECT(strcmp(dlg_choice(&s_dg, 0)->text, "Work?") == 0);
    EXPECT(strcmp(dlg_choice(&s_dg, 2)->text, "Bye") == 0);
    EXPECT(dlg_choice(&s_dg, 3) == NULL);
    world_flag_put(dw(), FLG_TOWER_PASS, 1);
    dlg_start(&s_dg, "t", -1);
    EXPECT_EQ(s_dg.city.dlg.nvis, 4);
    EXPECT(strcmp(dlg_choice(&s_dg, 2)->text, "Secret") == 0);
    dw()->job = 0;                                       /* an active job hides "Work?" */
    dlg_start(&s_dg, "t", -1);
    EXPECT_EQ(s_dg.city.dlg.nvis, 3);
    EXPECT(strcmp(dlg_choice(&s_dg, 0)->text, "Shop") == 0);
}

TEST(dlg_up_down_move_and_wrap_x_picks) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_DOWN);
    EXPECT_EQ(s_dg.city.dlg.sel, 1);
    dpress(PAD_UP);
    dpress(PAD_UP);
    EXPECT_EQ(s_dg.city.dlg.sel, 2);                     /* wrapped to the last */
    dpress(PAD_DOWN);
    EXPECT_EQ(s_dg.city.dlg.sel, 0);
    dpress(PAD_DOWN);
    dpress(PAD_CROSS);                                   /* "Shop" */
    EXPECT_EQ(s_dg.city.dlg.node, 3);
    EXPECT_EQ(s_dg.city.dlg.typed, 0);
    EXPECT_EQ(s_dg.city.dlg.sel, 0);
}

TEST(dlg_job_offer_shows_the_card_and_x_accepts) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_CROSS);                                   /* "Work?" */
    EXPECT_EQ(s_dg.city.dlg.node, 1);
    EXPECT_EQ(s_dg.city.dlg.card, 1);                    /* job 0 + 1 */
    dpress(PAD_CROSS);                                   /* still typing: completes */
    EXPECT_EQ(dw()->job, -1);
    dpress(PAD_CROSS);                                   /* the card: accept */
    EXPECT_EQ(dw()->job, 0);
    EXPECT_EQ(s_dg.city.dlg.card, 0);
    EXPECT(dlg_active(&s_dg));
    EXPECT_EQ(s_dg.city.dlg.nvis, 2);
    dpress(PAD_CROSS);                                   /* "Yes": accept again (no change) + rep */
    EXPECT_EQ(dw()->job, 0);
    EXPECT_EQ(dw()->rep[FAC_FIXERS], 5);
    EXPECT(!dlg_active(&s_dg));
}

TEST(dlg_job_card_o_declines) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_CROSS);
    dtyped();
    EXPECT_EQ(s_dg.city.dlg.card, 1);
    dpress(PAD_CIRCLE);
    EXPECT_EQ(s_dg.city.dlg.card, 0);
    EXPECT_EQ(dw()->job, -1);
    EXPECT(dlg_active(&s_dg));
    dpress(PAD_DOWN);
    dpress(PAD_CROSS);                                   /* "No" */
    EXPECT(!dlg_active(&s_dg));
    EXPECT_EQ(dw()->job, -1);
}

TEST(dlg_o_in_a_choice_list_ends_the_talk) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_CIRCLE);
    EXPECT(!dlg_active(&s_dg));
    dlg_start(&s_dg, "t", -1);                           /* O while typing also leaves */
    dpress(PAD_CIRCLE);
    EXPECT(!dlg_active(&s_dg));
}

TEST(dlg_node_without_choices_ends_on_x_after_its_effects) {
    dreset();
    world_flag_put(dw(), FLG_TOWER_PASS, 1);
    s_dg.run.meta.data = 5;
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_DOWN); dpress(PAD_DOWN);
    dpress(PAD_CROSS);                                   /* "Secret" */
    EXPECT_EQ(s_dg.city.dlg.node, 2);
    EXPECT_EQ(s_dg.run.meta.data, 15);
    EXPECT_EQ(s_dg.run.meta.data_total, 10);
    EXPECT_EQ(dw()->credits, 7);
    EXPECT_EQ(dw()->minute, 8 * 60 + 30);
    EXPECT(world_shard(dw(), 3));
    EXPECT_EQ(s_dg.city.dlg.nvis, 0);
    dtyped();
    EXPECT(dlg_active(&s_dg));
    dpress(PAD_CROSS);
    EXPECT(!dlg_active(&s_dg));
}

TEST(dlg_open_vendor_and_job_board_close_the_talk) {
    dreset();
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_DOWN);
    dpress(PAD_CROSS);                                   /* "Shop" */
    dtyped();
    dpress(PAD_CROSS);                                   /* "Clinic" */
    EXPECT(!dlg_active(&s_dg));
    EXPECT_EQ(s_dg.pf.screen, PF_VENDOR);
    EXPECT_EQ(s_dg.pf.vendor, ROOM_CLINIC);
    s_dg.pf.screen = PF_NONE;
    dlg_start(&s_dg, "t", -1);
    dtyped();
    dpress(PAD_DOWN);
    dpress(PAD_CROSS);
    dtyped();
    dpress(PAD_DOWN);
    dpress(PAD_CROSS);                                   /* "Board" */
    EXPECT(!dlg_active(&s_dg));
    EXPECT_EQ(s_dg.city.jobboard, 1);
    EXPECT_EQ(dlg_vendor_id("clinic"), CITY_VENDOR_CLINIC);
    EXPECT_EQ(dlg_vendor_id("weapons"), CITY_VENDOR_WEAPONS);
    EXPECT_EQ(dlg_vendor_id("blackmarket"), CITY_VENDOR_BLACKMARKET);
    EXPECT_EQ(dlg_vendor_id("shop"), CITY_VENDOR_SHOP);
    EXPECT_EQ(dlg_vendor_id("bank"), -1);
    EXPECT(dlg_open_vendor(&s_dg, CITY_VENDOR_SHOP));
    EXPECT_EQ(s_dg.pf.screen, PF_SHOP);
    EXPECT(dlg_open_vendor(&s_dg, CITY_VENDOR_BLACKMARKET));
    EXPECT_EQ(s_dg.pf.screen, PF_VENDOR);
    EXPECT_EQ(s_dg.pf.vendor, ROOM_BLACKMARKET);
    EXPECT(!dlg_open_vendor(&s_dg, 9));
}

static int cond1(uint8_t op, uint8_t a, int16_t n) { CityOp o = { op, a, n }; return city_cond(&s_dg, &o, 1); }

TEST(dlg_every_condition) {
    dreset();
    CityWorld *w = dw();
    EXPECT(city_cond(&s_dg, NULL, 0));                   /* no conditions: holds */
    EXPECT(!cond1(CO_FLAG, FLG_MET_GLITCH, 0));
    EXPECT(cond1(CO_NFLAG, FLG_MET_GLITCH, 0));
    world_flag_put(w, FLG_MET_GLITCH, 1);
    EXPECT(cond1(CO_FLAG, FLG_MET_GLITCH, 0));
    w->rep[FAC_MACHINE] = 10;
    EXPECT(cond1(CO_REP_GE, FAC_MACHINE, 10) && !cond1(CO_REP_GT, FAC_MACHINE, 10));
    EXPECT(cond1(CO_REP_LE, FAC_MACHINE, 10) && !cond1(CO_REP_LT, FAC_MACHINE, 10));
    EXPECT(cond1(CO_REP_LT, FAC_JACKALS, 1) && cond1(CO_REP_GT, FAC_JACKALS, -1));
    w->minute = 21 * 60;
    EXPECT(cond1(CO_NIGHT, 0, 0) && !cond1(CO_DAY, 0, 0));
    w->minute = 12 * 60;
    EXPECT(!cond1(CO_NIGHT, 0, 0) && cond1(CO_DAY, 0, 0));
    EXPECT(cond1(CO_NIGHT | CO_NOT, 0, 0));
    EXPECT(cond1(CO_JOB_NONE, 0, 0) && !cond1(CO_JOB_ACTIVE, 0, 0));
    w->job = 0;
    EXPECT(!cond1(CO_JOB_NONE, 0, 0) && cond1(CO_JOB_ACTIVE, 0, 0) && !cond1(CO_JOB_ACTIVE, 1, 0));
    EXPECT(cond1(CO_JOB_NONE | CO_NOT, 0, 0));
    EXPECT(!cond1(CO_JOB_DONE, 0, 0));
    world_set_job_done(w, 0, 1);
    EXPECT(cond1(CO_JOB_DONE, 0, 0) && !cond1(CO_JOB_DONE | CO_NOT, 0, 0));
    w->credits = 49;
    EXPECT(!cond1(CO_CREDITS_GE, 0, 50));
    w->credits = 50;
    EXPECT(cond1(CO_CREDITS_GE, 0, 50));
    s_dg.run.meta.data = 300;
    EXPECT(cond1(CO_DATA_GE, 0, 300) && !cond1(CO_DATA_GE, 0, 301));
    EXPECT(!cond1(99, 0, 0));                            /* unknown op: fails */
    CityOp two[2] = { { CO_FLAG, FLG_MET_GLITCH, 0 }, { CO_FLAG, FLG_TOWER_PASS, 0 } };
    EXPECT(!city_cond(&s_dg, two, 2));                   /* all must hold */
    world_flag_put(w, FLG_TOWER_PASS, 1);
    EXPECT(city_cond(&s_dg, two, 2));
}

TEST(dlg_every_effect_and_its_limits) {
    dreset();
    CityWorld *w = dw();
    CityOp e[] = {
        { EF_FLAG_SET, FLG_DOCK_DONE, 0 }, { EF_REP, FAC_STREET, 120 }, { EF_REP, FAC_JACKALS, -30 },
        { EF_DATA, 0, -50 }, { EF_CREDITS, 0, -9 }, { EF_TIME, 0, 600 }, { EF_SHARD, 11, 0 },
    };
    s_dg.run.meta.data = 20;
    w->credits = 4;
    city_effects(&s_dg, e, 7);
    EXPECT(world_flag_get(w, FLG_DOCK_DONE));
    EXPECT_EQ(w->rep[FAC_STREET], 100);
    EXPECT_EQ(w->rep[FAC_JACKALS], -30);
    EXPECT_EQ(s_dg.run.meta.data, 0);                    /* never below 0 */
    EXPECT_EQ(w->credits, 0);
    EXPECT_EQ(w->minute, 18 * 60);
    EXPECT(world_shard(w, 11));
    CityOp clr = { EF_FLAG_CLR, FLG_DOCK_DONE, 0 };
    city_effects(&s_dg, &clr, 1);
    EXPECT(!world_flag_get(w, FLG_DOCK_DONE));
    CityOp up = { EF_CREDITS, 0, 30000 };
    w->credits = WORLD_CREDITS_MAX - 5;
    city_effects(&s_dg, &up, 1);
    EXPECT_EQ(w->credits, WORLD_CREDITS_MAX);            /* the purse saturates */
    dlg_show_card(&s_dg, 0, 4);                          /* a card without a talk (place jobs) */
    EXPECT(dlg_active(&s_dg));
    EXPECT_EQ(s_dg.city.dlg.card_ent, 4);
    dpress(PAD_CIRCLE);
    EXPECT(!dlg_active(&s_dg));
}

/* ------------------------------------------------------------------ the generated cast (C38) */

static int starts_with(const char *s, const char *p) { return s && strncmp(s, p, strlen(p)) == 0; }

TEST(dlg_cast_dialogues_exist_with_voice_sized_trees) {
    dreset();
    dlg_use_table(NULL);
    jobs_use_table(NULL);
    const char *ids[] = { "vex", "rook", "glitch", "unit7", "han", "mara", "brick", "moth" };
    const int fac[] = { FAC_FIXERS, FAC_JACKALS, FAC_STREET, FAC_MACHINE, FAC_STREET, -1, -1, -1 };
    for (int i = 0; i < 8; i++) {
        int d = dlg_find(ids[i]);
        EXPECT(d >= 0);
        if (d < 0) continue;
        const DlgDef *def = &g_dlg_table.dlg[d];
        EXPECT(def->nnodes >= 3 && def->nnodes <= 8);
        if (fac[i] >= 0) EXPECT_EQ(def->faction, fac[i]);
        EXPECT(def->portrait != NULL);
        EXPECT(dlg_start(&s_dg, ids[i], -1));            /* every dialogue opens in a fresh world */
        s_dg.city.dlg.active = 0;
        meta_fresh(&s_dg.run.meta);
    }
}

TEST(dlg_cast_conversations_change_after_jobs) {
    dreset();
    dlg_use_table(NULL);
    jobs_use_table(NULL);
    CityWorld *w = dw();
    dlg_start(&s_dg, "glitch", -1);                      /* reaching the roof: met_glitch */
    EXPECT(world_flag_get(w, FLG_MET_GLITCH));
    EXPECT(starts_with(dlg_node(&s_dg)->text, "Whoa"));
    dlg_start(&s_dg, "glitch", -1);
    EXPECT(!starts_with(dlg_node(&s_dg)->text, "Whoa"));
    dlg_start(&s_dg, "vex", -1);
    EXPECT(starts_with(dlg_node(&s_dg)->text, "Neon Row"));
    world_set_job_done(w, JB_DOCK_CODES, 1);
    world_flag_put(w, FLG_DOCK_DONE, 1);
    dlg_start(&s_dg, "vex", -1);
    EXPECT(starts_with(dlg_node(&s_dg)->text, "The code buyer"));
    EXPECT_EQ(s_dg.city.dlg.card, JB_SCRAP_LEDGER + 1);
    s_dg.city.dlg.card = 0;
    world_flag_put(w, FLG_HALCYON_DOWN, 1);
    dlg_start(&s_dg, "vex", -1);
    EXPECT(starts_with(dlg_node(&s_dg)->text, "The recall channel"));
    /* Unit 7 hands the tower pass at night to someone the machine trusts */
    w->minute = 12 * 60;
    w->rep[FAC_MACHINE] = 10;
    dlg_start(&s_dg, "unit7", -1);
    EXPECT(!world_flag_get(w, FLG_TOWER_PASS));
    w->minute = 22 * 60;
    dlg_start(&s_dg, "unit7", -1);
    EXPECT(world_flag_get(w, FLG_TOWER_PASS));
}
