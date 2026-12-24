/* Dialogue engine (dialogue.h; CITY_SPEC C15, C16): start nodes by condition, typing, choices
 * filtered by `if`, effects of nodes (on entry) and choices (on pick), the job card, and the
 * conditions / effects every city table shares (CityOp, citydata.h). Pure C, no PSP calls.
 *
 * Input while a talk is on screen (C16): X completes the typing; once typed, up/down pick a choice
 * and X takes it; a node without visible choices closes on X; O leaves (treated as `end`). A job
 * card (job:offer, place jobs) shows once the text is typed: X accepts, O declines, then the
 * node's choices come back. open:vendor / open:jobboard close the talk and open their screen. */
#include <string.h>
#include "game/game.h"
#include "city/talk_layout.h"
#include "gen/dialogue_gen.h"

static const DlgTable *s_tab;

void dlg_use_table(const DlgTable *t) { s_tab = t; }
const DlgTable *dlg_table(void) { return s_tab ? s_tab : &g_dlg_table; }

int dlg_find(const char *id) {
    const DlgTable *t = dlg_table();
    for (int i = 0; id && i < t->ndlg; i++)
        if (strcmp(t->dlg[i].id, id) == 0) return i;
    return -1;
}

static CityWorld *world(struct Game *g) { return &g->run.meta.city; }

/* ------------------------------------------------------------------ conditions and effects */

static int cond_one(const Game *g, const CityOp *o) {
    const CityWorld *w = &g->run.meta.city;
    int rep = o->a < FAC_COUNT ? w->rep[o->a] : 0;
    switch (o->op & ~CO_NOT) {
    case CO_FLAG:       return world_flag_get(w, o->a);
    case CO_NFLAG:      return !world_flag_get(w, o->a);
    case CO_REP_GE:     return o->a < FAC_COUNT && rep >= o->n;
    case CO_REP_LE:     return o->a < FAC_COUNT && rep <= o->n;
    case CO_REP_GT:     return o->a < FAC_COUNT && rep > o->n;
    case CO_REP_LT:     return o->a < FAC_COUNT && rep < o->n;
    case CO_NIGHT:      return world_is_night(w);
    case CO_DAY:        return !world_is_night(w);
    case CO_JOB_NONE:   return w->job < 0;
    case CO_JOB_ACTIVE: return w->job == o->a;
    case CO_JOB_DONE:   return world_job_done(w, o->a);
    case CO_CREDITS_GE: return w->credits >= o->n;
    case CO_DATA_GE:    return g->run.meta.data >= (uint32_t)(o->n < 0 ? 0 : o->n);
    default:            return -1;     /* not a condition */
    }
}

int city_cond(const Game *g, const CityOp *op, int n) {
    for (int i = 0; i < n; i++) {
        int v = cond_one(g, &op[i]);
        if (v < 0) return 0;
        if (op[i].op & CO_NOT) v = !v;
        if (!v) return 0;
    }
    return 1;
}

static void end_talk(Game *g) {
    DlgState *st = &g->city.dlg;
    st->active = 0;
    st->card = 0;
    st->sel = 0;
    st->nvis = 0;
}

void city_effects(Game *g, const CityOp *op, int n) {
    CityWorld *w = world(g);
    MetaState *m = &g->run.meta;
    for (int i = 0; i < n; i++) {
        const CityOp *o = &op[i];
        switch (o->op) {
        case EF_FLAG_SET: world_flag_put(w, o->a, 1); break;
        case EF_FLAG_CLR: world_flag_put(w, o->a, 0); break;
        case EF_REP:      world_rep_add(w, o->a, o->n); break;
        case EF_DATA:
            if (o->n >= 0) { m->data += (uint32_t)o->n; m->data_total += (uint32_t)o->n; }
            else m->data = m->data > (uint32_t)-o->n ? m->data - (uint32_t)-o->n : 0;
            break;
        case EF_CREDITS: world_add_credits(w, o->n); break;
        case EF_JOB_OFFER:
            if (w->job != o->a && jobs_available(g, o->a)) dlg_show_card(g, o->a, -1);
            break;
        case EF_JOB_ACCEPT: jobs_accept(g, o->a); break;
        case EF_OPEN_VENDOR: end_talk(g); dlg_open_vendor(g, o->a); break;
        case EF_OPEN_JOBBOARD: end_talk(g); jobs_board_open(g); break;
        case EF_TIME:  world_add_minutes(w, o->n); break;
        case EF_SHARD: world_set_shard(w, o->a); break;
        default: break;
        }
    }
    if (n > 0) g->run.meta_dirty = 1;
}

/* ------------------------------------------------------------------ vendors */

int dlg_vendor_id(const char *type) {
    static const char *const k[CITY_VENDOR_COUNT] = { "clinic", "weapons", "blackmarket", "shop" };
    for (int i = 0; type && i < CITY_VENDOR_COUNT; i++)
        if (strcmp(k[i], type) == 0) return i;
    return -1;
}

int dlg_open_vendor(Game *g, int v) {
    static const int room[CITY_VENDOR_COUNT] = { ROOM_CLINIC, ROOM_WEAPONS, ROOM_BLACKMARKET, ROOM_SHOP };
    if (v < 0 || v >= CITY_VENDOR_COUNT) return 0;
    ProgFlow *f = &g->pf;               /* the same fields pf_update sets at a run's merchant */
    f->screen = v == CITY_VENDOR_SHOP ? PF_SHOP : PF_VENDOR;
    f->vendor = room[v];
    f->tab = PF_TAB_SHOP;
    f->sel = f->top = 0;
    f->shop_opened++;
    return 1;
}

/* ------------------------------------------------------------------ the talk */

const DlgDef *dlg_def(const Game *g) {
    const DlgState *st = &g->city.dlg;
    const DlgTable *t = dlg_table();
    if (!st->active || st->dialogue < 0 || st->dialogue >= t->ndlg) return NULL;
    return &t->dlg[st->dialogue];
}

const DlgNodeDef *dlg_node(const Game *g) {
    const DlgDef *d = dlg_def(g);
    int n = g->city.dlg.node;
    if (!d || n < 0 || n >= d->nnodes) return NULL;
    return &dlg_table()->node[d->node + n];
}

const DlgChoiceDef *dlg_choice(const Game *g, int k) {
    const DlgNodeDef *n = dlg_node(g);
    const DlgState *st = &g->city.dlg;
    if (!n || k < 0 || k >= st->nvis) return NULL;
    return &dlg_table()->choice[n->ch + st->vis[k]];
}

static int text_len(const Game *g) {
    const DlgNodeDef *n = dlg_node(g);
    return n && n->text ? (int)strlen(n->text) : 0;
}

int dlg_typing(const Game *g) { return dlg_node(g) && g->city.dlg.typed < text_len(g); }

static void filter_choices(Game *g) {
    DlgState *st = &g->city.dlg;
    const DlgNodeDef *n = dlg_node(g);
    const DlgTable *t = dlg_table();
    st->nvis = 0;
    for (int c = 0; n && c < n->nch && st->nvis < DLG_CHOICES_MAX; c++) {
        const DlgChoiceDef *ch = &t->choice[n->ch + c];
        if (city_cond(g, &t->op[ch->cond.at], ch->cond.n)) st->vis[st->nvis++] = c;
    }
    if (st->sel >= st->nvis) st->sel = 0;
}

static void enter_node(Game *g, int node) {
    DlgState *st = &g->city.dlg;
    st->node = node;
    st->typed = 0;
    st->sel = 0;
    st->timer = 0;
    const DlgNodeDef *n = dlg_node(g);
    if (!n) { end_talk(g); return; }
    city_effects(g, &dlg_table()->op[n->eff.at], n->eff.n);
    if (st->active) filter_choices(g);
}

int dlg_start(Game *g, const char *id, int ent) {
    int d = dlg_find(id);
    if (d < 0) return 0;
    const DlgTable *t = dlg_table();
    const DlgDef *def = &t->dlg[d];
    for (int s = 0; s < def->nstart; s++) {
        int node = t->start[def->start + s];
        const DlgNodeDef *n = &t->node[def->node + node];
        if (!city_cond(g, &t->op[n->cond.at], n->cond.n)) continue;
        DlgState *st = &g->city.dlg;
        st->active = 1;
        st->dialogue = d;
        st->ent = ent;
        st->card = 0;
        st->card_ent = -1;
        st->drop_armed = 0;
        enter_node(g, node);
        return 1;
    }
    return 0;
}

int dlg_active(const Game *g) { return g->city.dlg.active || g->city.dlg.card > 0; }

void dlg_show_card(Game *g, int job, int ent) {
    if (!jobs_def(job)) return;
    g->city.dlg.card = job + 1;
    g->city.dlg.card_ent = ent;
}

static void card_input(Game *g, unsigned pressed) {
    DlgState *st = &g->city.dlg;
    if (pressed & PAD_CROSS) {
        jobs_accept(g, st->card - 1);
        st->card = 0;
    } else if (pressed & PAD_CIRCLE) {
        st->card = 0;
    }
}

void dlg_update(Game *g, unsigned pressed) {
    DlgState *st = &g->city.dlg;
    st->timer++;
    if (!st->active) {                                   /* a card alone (a place job) */
        if (st->card > 0) card_input(g, pressed);
        return;
    }
    int typing = dlg_typing(g);
    if (st->card > 0 && !typing) { card_input(g, pressed); return; }
    if (pressed & PAD_CIRCLE) { end_talk(g); return; }
    if (typing) {
        st->typed = (pressed & PAD_CROSS) ? text_len(g) : talk_type_step(st->typed, text_len(g), DLG_TYPE_PER_FRAME);
        return;
    }
    if (st->nvis == 0) {
        if (pressed & PAD_CROSS) end_talk(g);
        return;
    }
    if (pressed & PAD_UP) st->sel = (st->sel + st->nvis - 1) % st->nvis;
    if (pressed & PAD_DOWN) st->sel = (st->sel + 1) % st->nvis;
    if (!(pressed & PAD_CROSS)) return;
    const DlgChoiceDef *ch = dlg_choice(g, st->sel);
    if (!ch) return;
    city_effects(g, &dlg_table()->op[ch->eff.at], ch->eff.n);
    if (!st->active) return;                             /* a vendor / the board took over */
    if (ch->go < 0) end_talk(g);
    else enter_node(g, ch->go);
}
