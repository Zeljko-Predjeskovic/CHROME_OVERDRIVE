/* Types of the generated city tables (CITY_SPEC C13, C15, C17, C32; SYSTEMS). tools/mapgen
 * dialogue.py, jobs.py and flags.py compile the JSON in data/ into const arrays of these types:
 * conditions and effects become small op arrays (CityOp), never strings parsed at run time.
 * Pure data, no code. Owner: SYSTEMS. */
#ifndef CITY_CITYDATA_H
#define CITY_CITYDATA_H
#include <stdint.h>

/* one condition (C15 `if`) or effect (C15 `do`); a = flag / faction / job / vendor / shard, n = number */
typedef struct { uint8_t op, a; int16_t n; } CityOp;
/* a slice of an op pool: ops[at .. at + n) */
typedef struct { uint16_t at; uint8_t n; } CityOps;

enum {
    /* conditions */
    CO_FLAG = 1,        /* flag a is set */
    CO_NFLAG,           /* flag a is not set */
    CO_REP_GE, CO_REP_LE, CO_REP_GT, CO_REP_LT,   /* rep of faction a <op> n */
    CO_NIGHT, CO_DAY,
    CO_JOB_NONE,        /* no active job */
    CO_JOB_ACTIVE,      /* job a is the active job */
    CO_JOB_DONE,        /* job a is done */
    CO_CREDITS_GE,      /* city credits >= n */
    CO_DATA_GE,         /* meta DATA >= n */
    CO_NOT = 0x80,      /* C62: or-ed onto a condition: `!job:none`, `!night` ... negated */
    /* effects */
    EF_FLAG_SET = 32, EF_FLAG_CLR,
    EF_REP,             /* rep of faction a += n (clamped) */
    EF_DATA,            /* DATA += n (n < 0 never below 0) */
    EF_CREDITS,         /* city credits += n (never below 0) */
    EF_JOB_OFFER,       /* show the job card of job a */
    EF_JOB_ACCEPT,      /* job a becomes the active job */
    EF_OPEN_VENDOR,     /* vendor screen a (CITY_VENDOR_*) */
    EF_OPEN_JOBBOARD,
    EF_TIME,            /* clock += n minutes */
    EF_SHARD            /* shard a found */
};
enum { CITY_VENDOR_CLINIC, CITY_VENDOR_WEAPONS, CITY_VENDOR_BLACKMARKET, CITY_VENDOR_SHOP, CITY_VENDOR_COUNT };

/* ---- dialogue (C15) */
typedef struct {
    const char *text;               /* one line, at most 36 characters */
    int16_t go;                     /* node index in the dialogue, -1 = end */
    CityOps cond, eff;
} DlgChoiceDef;
typedef struct {
    const char *text;               /* at most 4 lines of 38 characters after wrapping */
    CityOps cond, eff;
    uint16_t ch;                    /* first choice in the choice pool */
    uint8_t nch;                    /* 0..4 */
} DlgNodeDef;
typedef struct {
    const char *id, *speaker, *portrait;
    uint8_t faction;                /* Faction */
    uint8_t nstart;
    uint16_t start;                 /* first entry in the start pool (node indices, tried in order) */
    uint16_t node;                  /* first node in the node pool */
    uint8_t nnodes;
} DlgDef;
typedef struct {
    const DlgDef *dlg; int ndlg;
    const DlgNodeDef *node;
    const DlgChoiceDef *choice;
    const uint8_t *start;
    const CityOp *op;
} DlgTable;

/* ---- jobs (C17) */
enum { JG_NPC, JG_BOARD, JG_PLACE };
typedef struct {
    const char *id, *title, *brief;
    uint8_t giver;                  /* JG_* */
    const char *giver_id;           /* npc id / place entity id, NULL for the board */
    uint8_t kind;                   /* JOB_RUN | JOB_INFIL (jobs.h) */
    uint8_t tier, level, mission;   /* run tier; infil level 0..2, mission 0 codes 1 rescue 2 data */
    const char *at;                 /* the entrance entity where it starts */
    int16_t data, credits;          /* reward */
    int8_t rep[4];                  /* reward, per Faction */
    int16_t flag;                   /* reward flag, -1 = none */
    CityOps cond;
    uint8_t repeat, hour_from, hour_to;
} JobDef;
typedef struct {
    const JobDef *job; int njobs;
    const CityOp *op;
} JobTable;

#endif
