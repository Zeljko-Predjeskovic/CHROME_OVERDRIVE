/* Talk UI layout (CITY_SPEC C16, C19): wrapping at 38 characters, typing, boxes and rows, faction
 * colours, portrait names, and every generated dialogue / job / lore text fits its box. */
#include <string.h>
#include "test.h"
#include "city/talk_layout.h"
#include "city/world.h"
#include "gen/dialogue_gen.h"
#include "gen/jobs_gen.h"
#include "gen/lore_gen.h"

static int line_is(const char *s, TalkLine l, const char *want) {
    return (int)strlen(want) == l.len && strncmp(s + l.start, want, (size_t)l.len) == 0;
}

TEST(talk_wrap_breaks_between_words) {
    TalkLine l[8];
    const char *s = "Neon Row never sleeps. Neither do I.";
    EXPECT_EQ(talk_wrap(s, 38, l, 8), 1);
    EXPECT(line_is(s, l[0], s));
    const char *t = "aaa bbb ccc ddd";
    EXPECT_EQ(talk_wrap(t, 7, l, 8), 2);
    EXPECT(line_is(t, l[0], "aaa bbb"));
    EXPECT(line_is(t, l[1], "ccc ddd"));
    EXPECT_EQ(talk_wrap(t, 6, l, 8), 4);                 /* "aaa bbb" is 7: one word a line */
    EXPECT(line_is(t, l[3], "ddd"));
}

TEST(talk_wrap_cuts_long_words_and_honours_newlines) {
    TalkLine l[8];
    const char *s = "abcdefghij xy";
    EXPECT_EQ(talk_wrap(s, 4, l, 8), 4);
    EXPECT(line_is(s, l[0], "abcd"));
    EXPECT(line_is(s, l[1], "efgh"));
    EXPECT(line_is(s, l[2], "ij"));
    EXPECT(line_is(s, l[3], "xy"));
    const char *u = "abcdefgh ij";                       /* the rest of a cut word takes the next word */
    EXPECT_EQ(talk_wrap(u, 5, l, 8), 3);
    EXPECT(line_is(u, l[1], "fgh"));
    EXPECT(line_is(u, l[2], "ij"));
    EXPECT_EQ(talk_wrap(u, 6, l, 8), 2);
    EXPECT(line_is(u, l[1], "gh ij"));
    const char *n = "one\ntwo three";
    EXPECT_EQ(talk_wrap(n, 38, l, 8), 2);
    EXPECT(line_is(n, l[0], "one"));
    EXPECT(line_is(n, l[1], "two three"));
    EXPECT_EQ(talk_wrap("", 38, l, 8), 1);
    EXPECT_EQ(l[0].len, 0);
    EXPECT_EQ(talk_wrap("exactly", 7, l, 8), 1);
    EXPECT_EQ(talk_wrap("a b c d e f g h i j k", 1, l, 3), 11);   /* returns the need, fills max */
}

TEST(talk_typing_shows_two_characters_a_frame) {
    EXPECT_EQ(talk_type_step(0, 10, 2), 2);
    EXPECT_EQ(talk_type_step(9, 10, 2), 10);
    EXPECT_EQ(talk_type_step(10, 10, 2), 10);
    TalkLine l = { 5, 8 };
    EXPECT_EQ(talk_line_visible(&l, 0), 0);
    EXPECT_EQ(talk_line_visible(&l, 5), 0);
    EXPECT_EQ(talk_line_visible(&l, 9), 4);
    EXPECT_EQ(talk_line_visible(&l, 13), 8);
    EXPECT_EQ(talk_line_visible(&l, 99), 8);
}

static int inside(TalkRect in, TalkRect out) {
    return in.x >= out.x && in.y >= out.y && in.x + in.w <= out.x + out.w && in.y + in.h <= out.y + out.h;
}

TEST(talk_boxes_fit_the_screen_and_choices_stack) {
    TalkRect scr = { 0, 0, 480, 272 }, box = talk_box();
    EXPECT(inside(box, scr));
    EXPECT(inside(talk_portrait_rect(), box));
    EXPECT_EQ(talk_portrait_rect().w, TALK_PORTRAIT);
    for (int p = 0; p < 2; p++) {
        TalkRect t = talk_text_rect(p);
        EXPECT(inside(t, box));
        EXPECT(t.w >= TALK_COLS * TALK_CHAR_W);
        EXPECT(t.h >= TALK_LINES * TALK_LINE_H);
        if (p) EXPECT(t.x >= talk_portrait_rect().x + TALK_PORTRAIT);
        for (int n = 1; n <= 4; n++)
            for (int k = 0; k < n; k++) {
                TalkRect c = talk_choice_rect(k, n, p);
                EXPECT(inside(c, scr));
                if (k) EXPECT(c.y >= talk_choice_rect(k - 1, n, p).y + TALK_CHOICE_H);
            }
    }
    EXPECT(inside(talk_card_rect(), scr));
    EXPECT(inside(talk_board_rect(5), scr));
    for (int k = 0; k < 5; k++) EXPECT(inside(talk_board_row(k), talk_board_rect(5)));
}

TEST(talk_faction_colours_and_portrait_names) {
    EXPECT_EQ(talk_faction_rgb(FAC_JACKALS) >> 16 > 200, 1);        /* red */
    EXPECT_EQ(talk_faction_rgb(FAC_MACHINE) & 0xFF, 0xFF);          /* cyan: blue and green high */
    EXPECT((talk_faction_rgb(FAC_MACHINE) >> 16) < 0x80);
    EXPECT((talk_faction_rgb(FAC_FIXERS) >> 16) == 0xFF && (talk_faction_rgb(FAC_FIXERS) & 0xFF) < 0x60);   /* amber */
    EXPECT(((talk_faction_rgb(FAC_STREET) >> 8) & 0xFF) > 200 && (talk_faction_rgb(FAC_STREET) >> 16) < 0x80);   /* green */
    char s[40];
    talk_portrait_name("VEX", s, sizeof(s));
    EXPECT(strcmp(s, "portrait_vex") == 0);
    talk_portrait_name("DR. MARA", s, sizeof(s));
    EXPECT(strcmp(s, "portrait_drmara") == 0);
    talk_portrait_name("UNIT 7", s, sizeof(s));
    EXPECT(strcmp(s, "portrait_unit7") == 0);
    talk_portrait_name("A VERY LONG SPEAKER NAME INDEED", s, 12);
    EXPECT_EQ((int)strlen(s), 11);
    EXPECT_EQ(talk_rep_fill(0, 100), 50);
    EXPECT_EQ(talk_rep_fill(100, 100), 100);
    EXPECT_EQ(talk_rep_fill(-100, 100), 0);
    EXPECT_EQ(talk_rep_fill(-300, 100), 0);
}

TEST(talk_every_generated_text_fits_its_box) {
    TalkLine l[16];
    const DlgTable *t = &g_dlg_table;
    int nodes = 0;
    for (int d = 0; d < t->ndlg; d++)
        for (int n = 0; n < t->dlg[d].nnodes; n++) {
            const DlgNodeDef *nd = &t->node[t->dlg[d].node + n];
            EXPECT(talk_wrap(nd->text, TALK_COLS, l, 16) <= TALK_LINES);
            for (int c = 0; c < nd->nch; c++) EXPECT(strlen(t->choice[nd->ch + c].text) <= TALK_COLS - 2);
            nodes++;
        }
    EXPECT(nodes >= 8 * 3);
    for (int j = 0; j < g_job_table.njobs; j++) {
        EXPECT(talk_wrap(g_job_table.job[j].brief, TALK_COLS, l, 16) <= TALK_LINES);
        EXPECT(strlen(g_job_table.job[j].title) <= 20);
    }
    EXPECT_EQ(g_lore_count, 12);
    for (int i = 0; i < g_lore_count; i++) EXPECT(talk_wrap(g_lore[i], TALK_COLS, l, 16) <= 3);
}

/* B23 polish (picture test s27, s29): the board is as tall as its rows, and the journal's text
 * wraps inside the journal panel (it ran 6 px past the right edge at 38 columns) */
TEST(talk_board_fits_its_rows_and_journal_text_fits_its_panel) {
    for (int n = 1; n <= 5; n++) {
        TalkRect b = talk_board_rect(n);
        for (int k = 0; k < n; k++) EXPECT(inside(talk_board_row_of(k, n), b));
        if (n > 1) EXPECT(talk_board_rect(n).h > talk_board_rect(n - 1).h);
    }
    for (int k = 0; k < 5; k++) {
        TalkRect a = talk_board_row(k), b = talk_board_row_of(k, 5);
        EXPECT(a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h);
    }
    EXPECT(8 + TALK_JOURNAL_COLS * TALK_CHAR_W <= TALK_JOURNAL_W - 4);
    EXPECT(TALK_JOURNAL_COLS >= 30);
}

/* B24: the dialogue box draws ui_dialogue_frame as a 9-slice: corners once, edges and centre repeated
 * 1:1 (no stretching), the last piece of each run cropped. Every box pixel is covered exactly once. */
TEST(talk_nine_slice_covers_the_box_once_with_whole_pieces) {
    static TalkSlice s[512];
    int n = talk_nine_slice(TALK_BOX_W, TALK_BOX_H, 32, 32, 10, 1, s, 512);
    EXPECT(n > 9 && n <= 512);
    static unsigned char hit[TALK_BOX_H][TALK_BOX_W];
    memset(hit, 0, sizeof(hit));
    int ok_src = 1, ok_dst = 1;
    for (int i = 0; i < n; i++) {
        if (s[i].sx < 0 || s[i].sy < 0 || s[i].sx + s[i].w > 32 || s[i].sy + s[i].h > 32 || s[i].w <= 0 || s[i].h <= 0) ok_src = 0;
        if (s[i].dx < 0 || s[i].dy < 0 || s[i].dx + s[i].w > TALK_BOX_W || s[i].dy + s[i].h > TALK_BOX_H) { ok_dst = 0; continue; }
        for (int y = 0; y < s[i].h; y++)
            for (int x = 0; x < s[i].w; x++) hit[s[i].dy + y][s[i].dx + x]++;
    }
    EXPECT(ok_src);
    EXPECT(ok_dst);
    int once = 1;
    for (int y = 0; y < TALK_BOX_H; y++)
        for (int x = 0; x < TALK_BOX_W; x++) once &= hit[y][x] == 1;
    EXPECT(once);
    /* the four corners come from the four source corners */
    EXPECT_EQ(s[0].sx, 0); EXPECT_EQ(s[0].sy, 0); EXPECT_EQ(s[0].dx, 0); EXPECT_EQ(s[0].dy, 0);
    int far = 0;
    for (int i = 0; i < n; i++) far |= s[i].sx == 22 && s[i].sy == 22 && s[i].dx == TALK_BOX_W - 10 && s[i].dy == TALK_BOX_H - 10;
    EXPECT(far);
    /* too small a buffer draws nothing rather than half a frame */
    EXPECT_EQ(talk_nine_slice(TALK_BOX_W, TALK_BOX_H, 32, 32, 10, 1, s, 8), 0);
    /* centre=0 (the game): only the ring, inside TALK_SLICE_MAX, nothing in the inner rect */
    int m = talk_nine_slice(TALK_BOX_W, TALK_BOX_H, 32, 32, 10, 0, s, TALK_SLICE_MAX);
    EXPECT(m > 4 && m <= TALK_SLICE_MAX);
    int ring = 1;
    for (int i = 0; i < m; i++) ring &= s[i].dx < 10 || s[i].dy < 10 || s[i].dx + s[i].w > TALK_BOX_W - 10 || s[i].dy + s[i].h > TALK_BOX_H - 10;
    EXPECT(ring);
}
