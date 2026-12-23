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
#define PF_BASE_RAM       10      /* COMBAT_SPEC 5.1; combat_set_mods adds ram_max_bonus (R53) */
#define PF_MSG_FRAMES     60

typedef enum { PF_NONE, PF_OFFER, PF_SHOP, PF_VENDOR } PfScreen;   /* B21: PF_VENDOR (R93) */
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
    uint16_t flags_applied;       /* ActorMods.flags the progression set (debug flags are kept) */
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
    char msg_buf[32];             /* B21: messages with a number ("+60 CR") */
    int vendor;                   /* B21: RoomType of the open vendor screen */
    int top;                      /* B21: first visible row of a long vendor list */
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
int  pf_near_merchant(const struct Game *g);          /* shop or vendor room, doors open, in reach */

/* ---- B21 vendors (R93-R95 in docs/PROGRESSION_SPEC.md 12). One screen for the three vendors:
 * two tabs (L/R), rows (up/down, wrapping), X = the row's action, [] = upgrade (clinic), O = leave. */
#define PF_VENDOR_TABS    2
#define PF_VENDOR_VISIBLE 8       /* rows on screen; longer lists scroll */
#define PF_SELL_HUD_ROWS  UP_COUNT
typedef enum { VR_IMPLANT, VR_HEAL, VR_CAPACITY, VR_WEAPON, VR_MOD, VR_CURSE, VR_BOX, VR_SELL, VR_NONE } VendorRowKind;
typedef struct { uint8_t kind; int8_t id; } VendorRow;
/* the rows of a vendor tab: VR_IMPLANT x6 | VR_HEAL, VR_CAPACITY (clinic); VR_WEAPON x4 | VR_MOD x5
 * (weapons); VR_CURSE x3, VR_BOX | VR_SELL per owned upgrade (black market); returns the count */
int  pf_vendor_rows(const struct Game *g, int vendor, int tab, VendorRow *out, int max);
const char *pf_vendor_tab_name(int vendor, int tab);
const char *pf_vendor_npc(int room_type);             /* "MERCHANT", "CYBERDOC", "DEALER", "FIXER" */
const char *pf_vendor_title(int room_type);           /* "SHOP", "CLINIC", "WEAPONS", "BLACK MARKET" */
/* price of a row now (0 = free or nothing to pay), and whether it is owned / in hand / done */
int  pf_vendor_row_price(const struct Game *g, VendorRow r);
int  pf_vendor_row_done(const struct Game *g, VendorRow r);
const char *pf_vendor_row_name(VendorRow r);
const char *pf_vendor_row_desc(VendorRow r);
/* progress weapon id -> combat/weapons.h WeaponId (as int: WPN_NONE = -1) and the slot (R48) */
int  pf_weapon_of(int prog_weapon, int *slot);
/* gives one item to the player and the Progress: credits, implant, weapon (equip), medkit, chips */
void pf_give_item(struct Game *g, ItemRef it);
const char *pf_item_name(ItemRef it);                 /* "MEDKIT", implant or weapon name */

#endif
