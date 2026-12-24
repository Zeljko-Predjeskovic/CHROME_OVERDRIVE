/* Layout of the city talk UI (talk_layout.h). Pure C. */
#include <ctype.h>
#include <stdio.h>
#include "city/talk_layout.h"
#include "city/world.h"

int talk_wrap(const char *s, int width, TalkLine *out, int max) {
    int n = 0, i = 0;
    if (width < 1) width = 1;
    for (;;) {
        int start = i, j = i, best = -1;
        while (s[j] && s[j] != '\n') {
            int k = j;
            while (s[k] && s[k] != ' ' && s[k] != '\n') k++;
            if (k - start > width) break;
            best = k;
            if (s[k] == ' ') j = k + 1;
            else break;
        }
        if (best < 0) best = (s[start] == 0 || s[start] == '\n') ? start : start + width;
        if (n < max) { out[n].start = start; out[n].len = best - start; }
        n++;
        if (s[best] == 0) return n;
        i = (s[best] == ' ' || s[best] == '\n') ? best + 1 : best;
    }
}

int talk_line_visible(const TalkLine *l, int typed) {
    int v = typed - l->start;
    return v < 0 ? 0 : v > l->len ? l->len : v;
}

int talk_type_step(int typed, int len, int per_frame) {
    typed += per_frame;
    return typed > len ? len : typed;
}

TalkRect talk_box(void) { TalkRect r = { TALK_BOX_X, TALK_BOX_Y, TALK_BOX_W, TALK_BOX_H }; return r; }

TalkRect talk_portrait_rect(void) {
    TalkRect r = { TALK_BOX_X + TALK_PAD, TALK_BOX_Y + 18, TALK_PORTRAIT, TALK_PORTRAIT };
    return r;
}

/* the text area: under the name line, right of the portrait when there is one */
TalkRect talk_text_rect(int has_portrait) {
    int x = TALK_BOX_X + TALK_PAD + (has_portrait ? TALK_PORTRAIT + TALK_PAD : 0);
    TalkRect r = { x, TALK_BOX_Y + 18, TALK_BOX_X + TALK_BOX_W - TALK_PAD - x, TALK_LINES * TALK_LINE_H };
    return r;
}

/* choices go in a column above the box's top edge, right-aligned, bottom-up (the box keeps the text) */
TalkRect talk_choice_rect(int k, int n, int has_portrait) {
    (void)has_portrait;
    int w = (TALK_COLS + 2) * TALK_CHAR_W + 8;
    int x = TALK_BOX_X + TALK_BOX_W - w;
    int y = TALK_BOX_Y - 4 - (n - k) * TALK_CHOICE_H;
    TalkRect r = { x, y, w, TALK_CHOICE_H };
    return r;
}

TalkRect talk_card_rect(void) {
    TalkRect r = { (480 - TALK_CARD_W) / 2, 30, TALK_CARD_W, TALK_CARD_H };
    return r;
}

TalkRect talk_board_rect(int rows) {
    int h = 34 + rows * TALK_BOARD_ROW_H + 20;
    TalkRect r = { (480 - TALK_BOARD_W) / 2, (272 - h) / 2, TALK_BOARD_W, h };
    return r;
}

TalkRect talk_board_row_of(int k, int rows) {
    TalkRect b = talk_board_rect(rows < 1 ? 1 : rows);
    TalkRect r = { b.x + 8, b.y + 30 + k * TALK_BOARD_ROW_H, b.w - 16, TALK_BOARD_ROW_H - 2 };
    return r;
}

TalkRect talk_board_row(int k) { return talk_board_row_of(k, 5); }

uint32_t talk_faction_rgb(int f) {
    switch (f) {
    case FAC_JACKALS: return 0xFF4650;   /* red */
    case FAC_MACHINE: return 0x28E6FF;   /* cyan */
    case FAC_FIXERS:  return 0xFFB428;   /* amber */
    case FAC_STREET:  return 0x50F064;   /* green */
    default:          return 0xFFFFFF;
    }
}

void talk_portrait_name(const char *speaker, char *out, int n) {
    if (n <= 0) return;
    int k = snprintf(out, (size_t)n, "portrait_");
    if (k >= n) return;
    for (const char *s = speaker; s && *s && k < n - 1; s++)
        if (isalnum((unsigned char)*s)) out[k++] = (char)tolower((unsigned char)*s);
    out[k] = 0;
}

int talk_rep_fill(int rep, int w) {
    if (rep < WORLD_REP_MIN) rep = WORLD_REP_MIN;
    if (rep > WORLD_REP_MAX) rep = WORLD_REP_MAX;
    return (rep - WORLD_REP_MIN) * w / (WORLD_REP_MAX - WORLD_REP_MIN);
}
