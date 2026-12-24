/* City talk UI (draw_talk.h; CITY_SPEC C16, C18, C19): the dialogue box, the job card, the job board
 * and the pause journal, drawn in the 2D pass on top of the city picture. The layout is
 * src/city/talk_layout.c (host-tested); this file only draws. The look of the hub screens: navy
 * panels with neon edges; ui_dialogue_frame from chrome.pak when ART made it, gfx rects otherwise.
 * Only reads the Game. */
#include <stdio.h>
#include <string.h>
#include "gfx.h"
#include "game/draw_talk.h"
#include "game/draw_sprites.h"
#include "game/game.h"
#include "city/talk_layout.h"
#include "gen/flags_gen.h"
#include "gen/lore_gen.h"

#define C_PANEL   RGBA(8, 9, 26, 228)
#define C_ROW     RGBA(20, 22, 52, 230)
#define C_SEL     RGBA(40, 30, 90, 240)
#define C_PINK    RGBA(255, 60, 200, 255)
#define C_CYAN    RGBA(40, 230, 255, 255)
#define C_WHITE   RGBA(255, 255, 255, 255)
#define C_DIM     RGBA(150, 150, 180, 255)
#define C_YELLOW  RGBA(255, 220, 60, 255)

static uint32_t rgb(uint32_t x) { return RGBA((x >> 16) & 255, (x >> 8) & 255, x & 255, 255); }

static void panel(TalkRect r, uint32_t edge) {
    gfx_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h, C_PANEL);
    gfx_frame((float)r.x, (float)r.y, (float)r.w, (float)r.h, 1, edge);
    gfx_line((float)r.x + 2, (float)r.y + 2, (float)(r.x + r.w - 2), (float)r.y + 2, 1, col_a(edge, 120));
}

/* draws text wrapped at `cols` (<= TALK_COLS); `typed` characters visible (-1 = all); returns lines drawn */
static int text_block(const char *s, int cols, int x, int y, int typed, int max_lines, uint32_t c) {
    TalkLine l[8];
    int n = talk_wrap(s, cols, l, 8);
    if (n > max_lines) n = max_lines;
    if (n > 8) n = 8;
    char buf[TALK_COLS + 1];
    for (int i = 0; i < n; i++) {
        int v = typed < 0 ? l[i].len : talk_line_visible(&l[i], typed);
        if (v > TALK_COLS) v = TALK_COLS;
        memcpy(buf, s + l[i].start, (size_t)v);
        buf[v] = 0;
        gfx_text((float)x, (float)(y + i * TALK_LINE_H), buf, c, 1);
    }
    return n;
}

static int portrait(const DlgDef *d, TalkRect r, uint32_t fc) {
    char name[40];
    const char *p = d->portrait;
    if (!p || !draw_ui_has(p)) {
        talk_portrait_name(d->speaker, name, sizeof(name));
        p = draw_ui_has(name) ? name : NULL;
    }
    gfx_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h, RGBA(4, 4, 14, 255));
    if (p) draw_ui(p, 0, (float)r.x, (float)r.y, C_WHITE);
    else {                                             /* a framed initial */
        char ini[2] = { d->speaker[0], 0 };
        gfx_text_c((float)(r.x + r.w / 2), (float)(r.y + r.h / 2 - 14), ini, fc, 4);
    }
    gfx_frame((float)r.x, (float)r.y, (float)r.w, (float)r.h, 1, fc);
    return 1;
}

static void dialogue_box(const Game *g) {
    const DlgDef *d = dlg_def(g);
    const DlgNodeDef *n = dlg_node(g);
    if (!d || !n) return;
    const DlgState *st = &g->city.dlg;
    uint32_t fc = rgb(talk_faction_rgb(d->faction));
    TalkRect box = talk_box();
    int fw = 0, fh = 0;
    static TalkSlice sl[TALK_SLICE_MAX];   /* B24: the frame's ring as a 9-slice (1:1), the inside one quad */
    int ns = draw_ui_size("ui_dialogue_frame", &fw, &fh) ? talk_nine_slice(box.w, box.h, fw, fh, 10, 0, sl, TALK_SLICE_MAX) : 0;
    if (ns > 0) {
        gfx_rect((float)(box.x + 10), (float)(box.y + 10), (float)(box.w - 20), (float)(box.h - 20), RGBA(8, 10, 26, 236));
        for (int y = box.y + 12; y < box.y + box.h - 10; y += 4)   /* the frame's scanlines, period 4 */
            gfx_rect((float)(box.x + 10), (float)y, (float)(box.w - 20), 1, RGBA(20, 26, 54, 160));
    }
    if (ns > 0)
        for (int i = 0; i < ns; i++)
            draw_ui_crop("ui_dialogue_frame", 0, sl[i].sx, sl[i].sy, sl[i].w, sl[i].h, (float)(box.x + sl[i].dx), (float)(box.y + sl[i].dy), C_WHITE);
    else panel(box, C_CYAN);
    gfx_line((float)box.x, (float)box.y, (float)(box.x + 120), (float)box.y, 2, fc);
    gfx_text((float)(box.x + TALK_PAD), (float)(box.y + 6), d->speaker, fc, 1);
    portrait(d, talk_portrait_rect(), fc);
    TalkRect tr = talk_text_rect(1);
    text_block(n->text, TALK_COLS, tr.x, tr.y, st->typed, TALK_LINES, C_WHITE);
    if (dlg_typing(g)) return;
    if (st->card > 0) return;                          /* the card is on top */
    if (st->nvis == 0) {
        if ((g->frame / 20) & 1) gfx_text((float)(box.x + box.w - 20), (float)(box.y + box.h - 12), "X", C_PINK, 1);
        return;
    }
    {   /* the choice column above the box gets its own panel: it reads over any street */
        TalkRect a = talk_choice_rect(0, st->nvis, 1), z = talk_choice_rect(st->nvis - 1, st->nvis, 1);
        TalkRect col = { a.x - 3, a.y - 3, a.w + 3, z.y + z.h - a.y + 5 };
        panel(col, fc);
    }
    for (int k = 0; k < st->nvis; k++) {
        const DlgChoiceDef *c = dlg_choice(g, k);
        TalkRect r = talk_choice_rect(k, st->nvis, 1);
        int sel = k == st->sel;
        gfx_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h - 1, sel ? C_SEL : C_ROW);
        if (sel) gfx_rect((float)r.x, (float)r.y, 2, (float)r.h - 1, C_PINK);
        char line[TALK_COLS + 4];
        snprintf(line, sizeof(line), "%s %s", sel ? ">" : " ", c ? c->text : "");
        gfx_text((float)(r.x + 4), (float)(r.y + 2), line, sel ? C_WHITE : C_DIM, 1);
    }
}

static void job_card(const Game *g, int job) {
    const JobDef *d = jobs_def(job);
    if (!d) return;
    TalkRect r = talk_card_rect();
    panel(r, C_YELLOW);
    char s[64];
    gfx_text((float)(r.x + 10), (float)(r.y + 8), "JOB OFFER", C_DIM, 1);
    gfx_text((float)(r.x + 10), (float)(r.y + 20), d->title, C_YELLOW, 2);
    jobs_kind_text(job, s, sizeof(s));
    gfx_text((float)(r.x + 10), (float)(r.y + 40), s, C_CYAN, 1);
    text_block(d->brief, TALK_COLS, r.x + 10, r.y + 54, -1, 4, C_WHITE);
    jobs_reward_text(job, s, sizeof(s));
    gfx_text((float)(r.x + 10), (float)(r.y + r.h - 30), s, C_YELLOW, 1);
    gfx_text((float)(r.x + 10), (float)(r.y + r.h - 14), "X ACCEPT   O DECLINE", C_PINK, 1);
    (void)g;
}

static void job_board(const Game *g) {
    const CityState *c = &g->city;
    int rows = c->board_n < 1 ? 1 : c->board_n > JOBS_BOARD_MAX ? JOBS_BOARD_MAX : c->board_n;
    TalkRect b = talk_board_rect(rows);
    panel(b, C_PINK);
    gfx_text((float)(b.x + 10), (float)(b.y + 10), "JOB BOARD", C_PINK, 2);
    if (c->board_n == 0) gfx_text((float)(b.x + 10), (float)(b.y + 40), "NO WORK TODAY. COME BACK TOMORROW.", C_DIM, 1);
    char s[64];
    for (int k = 0; k < c->board_n && k < JOBS_BOARD_MAX; k++) {
        int j = c->board_jobs[k];
        const JobDef *d = jobs_def(j);
        TalkRect r = talk_board_row_of(k, rows);
        int sel = k == c->board_sel;
        gfx_rect((float)r.x, (float)r.y, (float)r.w, (float)r.h, sel ? C_SEL : C_ROW);
        if (sel) gfx_rect((float)r.x, (float)r.y, 2, (float)r.h, C_PINK);
        if (!d) continue;
        gfx_text((float)(r.x + 6), (float)(r.y + 3), d->title, sel ? C_WHITE : C_DIM, 1);
        jobs_kind_text(j, s, sizeof(s));
        gfx_text((float)(r.x + 150), (float)(r.y + 3), s, C_CYAN, 1);
        jobs_reward_text(j, s, sizeof(s));
        gfx_text((float)(r.x + 6), (float)(r.y + 15), s, C_YELLOW, 1);
    }
    gfx_text((float)(b.x + 10), (float)(b.y + b.h - 14), "X ACCEPT   O LEAVE", C_PINK, 1);
}

static void journal(const Game *g) {
    const CityWorld *w = &g->run.meta.city;
    int x = TALK_JOURNAL_X, y = 16, wd = TALK_JOURNAL_W;
    TalkRect r = { x, y, wd, 240 };
    panel(r, C_CYAN);
    char s[64];
    gfx_text((float)(x + 8), (float)(y + 6), "JOURNAL", C_CYAN, 2);
    world_clock_text(w, s, sizeof(s));
    gfx_text((float)(x + wd - 8 - gfx_text_w(s, 1)), (float)(y + 8), s, C_DIM, 1);
    int yy = y + 26;
    const JobDef *d = jobs_def(w->job);
    if (d) {
        gfx_text((float)(x + 8), (float)yy, d->title, C_YELLOW, 1);
        yy += 11;
        yy += text_block(d->brief, TALK_JOURNAL_COLS, x + 8, yy, -1, 4, C_WHITE) * TALK_LINE_H;
        gfx_text((float)(x + 8), (float)yy, g->city.dlg.drop_armed ? "X AGAIN: DROP THE JOB" : "X X  DROP JOB",
                 g->city.dlg.drop_armed ? C_PINK : C_DIM, 1);
    } else {
        gfx_text((float)(x + 8), (float)yy, "NO ACTIVE JOB", C_DIM, 1);
    }
    yy += 16;
    for (int f = 0; f < FAC_COUNT; f++) {               /* reputation bars */
        char name[16];
        snprintf(name, sizeof(name), "%s", world_faction_name(f));
        for (char *p = name; *p; p++) if (*p >= 'a' && *p <= 'z') *p = (char)(*p - 32);
        uint32_t fc = rgb(talk_faction_rgb(f));
        gfx_text((float)(x + 8), (float)yy, name, fc, 1);
        int bw = 120;
        gfx_rect((float)(x + 64), (float)(yy + 1), (float)bw, 5, C_ROW);
        gfx_rect((float)(x + 64), (float)(yy + 1), (float)talk_rep_fill(w->rep[f], bw), 5, fc);
        gfx_rect((float)(x + 64 + bw / 2), (float)yy, 1, 7, C_WHITE);
        snprintf(s, sizeof(s), "%d", w->rep[f]);
        gfx_text((float)(x + 64 + bw + 6), (float)yy, s, C_DIM, 1);
        yy += 11;
    }
    yy += 4;
    gfx_text((float)(x + 8), (float)yy, "KNOWN", C_CYAN, 1);
    yy += 11;
    for (int i = 0; i < g_flag_count && yy < y + 220; i++)
        if (g_flag_labels[i] && g_flag_labels[i][0] && world_flag_get(w, i)) {
            gfx_text((float)(x + 12), (float)yy, g_flag_labels[i], C_WHITE, 1);
            yy += 10;
        }
    snprintf(s, sizeof(s), "SHARDS %d/%d   CR %d", world_shards_found(w), g_lore_count, (int)w->credits);
    gfx_text((float)(x + 8), (float)(y + 226), s, C_YELLOW, 1);
}

void draw_talk(const Game *g) {
    const CityState *c = &g->city;
    if (c->screen == CITY_SCR_PAUSE) journal(g);
    if (c->jobboard) job_board(g);
    if (c->dlg.active) dialogue_box(g);
    if (c->dlg.card > 0 && (!c->dlg.active || !dlg_typing(g))) job_card(g, c->dlg.card - 1);
}
