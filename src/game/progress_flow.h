/* Progression in the run (B15, proposals R41-R55 in docs/PROGRESSION_SPEC.md 11): XP from kills
 * and perfect parries, level-up offers in quiet moments, credits and floor pickups, the merchant
 * screen with a CYBERWARE tab, and PlayerMods onto the player's Actor after every change.
 * Only active in run mode. game.c calls pf_events (after combat_step) and pf_update (every frame,
 * returns 1 while a screen freezes the fight); run_flow.c calls pf_run_start / pf_enter_room.
 * Pure C, no PSP calls: unit-tested through game_update. Drawing is in ui_progress.c. */
#ifndef GAME_PROGRESS_FLOW_H
#define GAME_PROGRESS_FLOW_H
#include <stdint.h>
#include "progress/progress.h"

#define PF_QUIET_FRAMES   30      /* R42: room clear, then this long before an offer shows */
#define PF_PICKUP_MAX     16
#define PF_PICKUP_LIFE    600     /* R45: RAM/HP pickups vanish after 10 s (blink the last 2 s) */
#define PF_PICKUP_BLINK   120
#define PF_PICKUP_MAGNET  24.0f   /* R45: E; inside it a pickup flies to the player */
#define PF_PICKUP_SPEED   2.5f    /* E per frame while it flies */
#define PF_PICKUP_TAKE    8.0f    /* E: collected */
#define PF_PICKUP_SPREAD  12.0f   /* E: pickups of one kill lie around the body */
#define PF_FLOAT_MAX      8
#define PF_FLOAT_FRAMES   45      /* "+12 CR" rises for this long */
#define PF_SHOP_REACH     40.0f   /* R49: E from the merchant at which X opens the shop */
#define PF_MERCHANT_X     0.0f
#define PF_MERCHANT_Y     (-44.0f)
#define PF_BASE_RAM       10      /* COMBAT_SPEC 5.1; ram_max = this + PlayerMods.ram_max_bonus (R53) */
#define PF_MSG_FRAMES     60

typedef enum { PF_NONE, PF_OFFER, PF_SHOP } PfScreen;
typedef enum { PF_TAB_SHOP, PF_TAB_CYBER, PF_TAB_COUNT } PfTab;
typedef enum { PK_RAM, PK_HP, PK_ITEM } PickupKind;

typedef struct {
    float x, y;
    int16_t life;                 /* frames left; items: -1 = never vanish (R45) */
    uint8_t alive, kind;          /* PickupKind */
    int16_t amount;               /* RAM / HP */
    ItemRef item;                 /* PK_ITEM */
} Pickup;

typedef struct {
    float x, y;
    int16_t age;                  /* 0 = free */
    uint32_t color;               /* RGBA, the draw code uses it as is */
    char text[20];
} FloatText;

typedef struct {
    Progress p;
    PlayerMods mods;              /* last applied */
    int ram_bonus_applied;        /* ram_max_bonus already added to the player's ram_max */
    int screen;                   /* PfScreen */
    int sel;                      /* offer card / shop slot / implant row */
    int tab;                      /* PfTab */
    int quiet;                    /* frames the room has been quiet */
    int shop_room;                /* room whose stock is open, -1 = none */
    int last_room;
    Pickup pk[PF_PICKUP_MAX];
    FloatText ft[PF_FLOAT_MAX];
    const char *msg;              /* shop screen message */
    int msg_frames;
    /* counters for the gate test and the HUD (this run) */
    int levelups, offers_taken, credits_earned, pickups_taken, shop_opened, bought;
} ProgFlow;

struct Game;
void pf_run_start(struct Game *g);                    /* fresh Progress with g->run.seed */
void pf_events(struct Game *g);                       /* the events of the last combat_step */
int  pf_update(struct Game *g, unsigned *pressed);    /* 1 = a screen is open: no fight this frame */
void pf_enter_room(struct Game *g, int from, int to); /* run_flow: before the new room is set up */
void pf_apply(struct Game *g);                        /* progress_mods + progress_apply_mods + RAM max */
int  pf_frozen(const struct Game *g);
int  pf_near_merchant(const struct Game *g);          /* shop room, doors open, in reach */
/* progress weapon id -> combat/weapons.h WeaponId (as int: WPN_NONE = -1) and the slot (R48) */
int  pf_weapon_of(int prog_weapon, int *slot);
/* gives one item to the player and the Progress: credits, implant, weapon (equip), medkit, chips */
void pf_give_item(struct Game *g, ItemRef it);
const char *pf_item_name(ItemRef it);                 /* "MEDKIT", implant or weapon name */

#endif
