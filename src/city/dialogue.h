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
} DlgState;

struct Game;
/* starts dialogue `id` spoken by city entity `ent` (-1 = none); 0 if the id is unknown */
int  dlg_start(struct Game *g, const char *id, int ent);
int  dlg_active(const struct Game *g);
/* one frame while active: typing, choices, effects (flags, rep, jobs, vendors, time) */
void dlg_update(struct Game *g, unsigned pressed);

#endif
