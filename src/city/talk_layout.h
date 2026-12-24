/* Layout of the city talk UI (CITY_SPEC C16, C18, C19), pure and host-tested: text wrapping at 38
 * characters (the same algorithm as tools/mapgen/cityops.py wrap, so the validator counts the lines
 * drawn here), typing, the boxes and rows of the dialogue box, the job card, the job board and the
 * pause journal, the faction colours and the portrait name. draw_talk.c only draws these. Owner: SYSTEMS. */
#ifndef CITY_TALK_LAYOUT_H
#define CITY_TALK_LAYOUT_H
#include <stdint.h>

#define TALK_COLS        38         /* characters per line */
#define TALK_LINES       4          /* lines of a node text */
#define TALK_CHAR_W      6          /* the 5x7 font at scale 1, with its gap */
#define TALK_LINE_H      11
/* the dialogue box at the bottom (480 x 272 screen) */
#define TALK_BOX_X       8
#define TALK_BOX_W       464
#define TALK_BOX_H       100
#define TALK_BOX_Y       (272 - TALK_BOX_H - 6)
#define TALK_PORTRAIT    64
#define TALK_PAD         8
#define TALK_CHOICE_H    12
/* the job card in the middle */
#define TALK_CARD_W      260
#define TALK_CARD_H      124
/* the job board */
#define TALK_BOARD_W     360
#define TALK_BOARD_ROW_H 30
/* the journal (right half of the pause screen) */
#define TALK_JOURNAL_X   244
#define TALK_JOURNAL_W   228
#define TALK_JOURNAL_COLS 35        /* characters per journal line (8 px margin, fits TALK_JOURNAL_W) */

typedef struct { int start, len; } TalkLine;   /* a substring of the text */
typedef struct { int x, y, w, h; } TalkRect;

/* greedy word wrap; a word longer than width is cut, '\n' breaks. Fills up to max lines and
 * returns the number of lines the whole text needs (may be more than max). */
int  talk_wrap(const char *s, int width, TalkLine *out, int max);
/* characters of line l to draw when `typed` characters of the text are shown */
int  talk_line_visible(const TalkLine *l, int typed);
/* typing: the next `typed` (DLG_TYPE_PER_FRAME a frame, never past len) */
int  talk_type_step(int typed, int len, int per_frame);

/* the dialogue box: with a portrait the text starts right of it */
TalkRect talk_box(void);
TalkRect talk_portrait_rect(void);
TalkRect talk_text_rect(int has_portrait);
/* choice k of n, laid out bottom-up inside the box under the text */
TalkRect talk_choice_rect(int k, int n, int has_portrait);
TalkRect talk_card_rect(void);
TalkRect talk_board_rect(int rows);
TalkRect talk_board_row(int k);

/* B24: one piece of a 9-slice frame: source rect (sx, sy, w, h) drawn 1:1 at (dx, dy) in the box */
typedef struct { short sx, sy, dx, dy, w, h; } TalkSlice;
#define TALK_SLICE_MAX 128
/* fills out[] with the pieces that cover a bw x bh box from a sw x sh source with corner c; corners
 * once, edges (and with centre=1 the centre) repeated 1:1, the last piece cropped. Returns the count,
 * 0 if max is too small. centre=0 leaves the inner rect to the caller (one flat quad instead of ~260) */
int  talk_nine_slice(int bw, int bh, int sw, int sh, int c, int centre, TalkSlice *out, int max);
TalkRect talk_board_row_of(int k, int rows);   /* row k of a board sized for `rows` */

/* C16: the speaker's name colour, 0xRRGGBB: jackals red, machine cyan, fixers amber, street green */
uint32_t talk_faction_rgb(int faction);
/* "portrait_<speaker lower>" with spaces and dots dropped ("DR. MARA" -> "portrait_drmara") */
void talk_portrait_name(const char *speaker, char *out, int n);
/* reputation -100..100 as a bar fill 0..w (0 rep = half) */
int  talk_rep_fill(int rep, int w);

#endif
