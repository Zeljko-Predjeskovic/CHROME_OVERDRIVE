/* Dialogue engine and state (CITY_SPEC C15, C16). Owner: SYSTEMS. Dialogues are generated from
 * data/dialogue/<id>.json into src/gen/dialogue_gen.c. Pure C, unit-tested. Other parts only use
 * dlg_start / dlg_active / dlg_update. */
#ifndef CITY_DIALOGUE_H
#define CITY_DIALOGUE_H
#include <stdint.h>

#define DLG_CHOICES_MAX 4

typedef struct {
    int active;                     /* a dialogue is on screen */
    int dialogue;                   /* index in the generated table */
    int node;
    int sel;
    int typed;                      /* characters shown so far */
    int nvis;                       /* visible choices */
    int vis[DLG_CHOICES_MAX];       /* choice index of each visible choice */
    int ent;                        /* city entity that speaks, -1 */
    int timer;
    /* SYSTEMS additions (append-only) */
    int card;                       /* job card on screen: job index + 1, 0 = none (C15 job:offer, C18 place jobs) */
    int card_ent;                   /* the place entity that offered it, -1 = from a dialogue */
    int drop_armed;                 /* pause journal: the first X asks, the second drops the job */
} DlgState;

struct Game;
/* starts dialogue `id` spoken by city entity `ent` (-1 = none); 0 if the id is unknown */
int  dlg_start(struct Game *g, const char *id, int ent);
int  dlg_active(const struct Game *g);
/* one frame while active: typing, choices, effects (flags, rep, jobs, vendors, time) */
void dlg_update(struct Game *g, unsigned pressed);

/* ---- SYSTEMS additions (append-only) */
#include "city/citydata.h"
#define DLG_TYPE_PER_FRAME 2        /* C16: characters typed per frame */
/* the table dialogues come from: the generated one (NULL) or a test table */
void dlg_use_table(const DlgTable *t);
const DlgTable *dlg_table(void);
int  dlg_find(const char *id);                           /* -1 */
/* the dialogue / node on screen (NULL when none) */
const DlgDef *dlg_def(const struct Game *g);
const DlgNodeDef *dlg_node(const struct Game *g);
const DlgChoiceDef *dlg_choice(const struct Game *g, int k);   /* k-th visible choice */
int  dlg_typing(const struct Game *g);                   /* 1 while the text is still typing out */
/* conditions and effects (C15); ops come from the dialogue or the job table */
int  city_cond(const struct Game *g, const CityOp *op, int n);
void city_effects(struct Game *g, const CityOp *op, int n);
/* C15 open:vendor:<type>: opens the existing vendor screen (progress_flow: g->pf.screen = PF_VENDOR
 * with the vendor's RoomType, or PF_SHOP). The city must then hand input to pf_update while
 * g->pf.screen != PF_NONE. 0 if the type is unknown. Also for vendor entities (CORE). */
int  dlg_open_vendor(struct Game *g, int city_vendor);
int  dlg_vendor_id(const char *type);                    /* "clinic" -> CITY_VENDOR_CLINIC, -1 */
/* the job card (C15 job:offer, C18 place jobs): shown on top of the dialogue or alone;
 * X accepts, O declines */
void dlg_show_card(struct Game *g, int job, int ent);

#endif
