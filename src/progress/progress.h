/* Run progression (docs/PROGRESSION_SPEC.md, proposals R1-R20): XP and level-ups with upgrade
 * offers, loot and credits, a merchant, cyberware with slots and capacity, and the fold of all of
 * it into one PlayerMods struct that the game maps onto the player's Actor.
 * Pure C: no PSP calls, no malloc, no dependency on game.c; deterministic from the run seed. */
#ifndef PROGRESS_H
#define PROGRESS_H
#include <stdint.h>
#include "combat/ai.h"             /* AiKind: who was killed */

/* ---- fixed point for multipliers in PlayerMods: 256 = x1.0 (same scale as FX_ONE in combat) */
#define PM_ONE 256

/* ---- XP and levels (R1-R4) */
#define PROG_MAX_LEVEL 20
int progress_xp_for_kill(AiKind kind);          /* R1 */
#define PROG_XP_FINISHER       5                /* R2: bonus on top of the kill */
#define PROG_XP_PERFECT_PARRY  2
int progress_xp_to_next(int level);             /* R3: XP from `level` to level+1; 0 at the cap */
#define PROG_XP_BASE 70                         /* B17, R66: 70 + 40 x (L - 1), replaces R3's 40 + 20 x (L - 1) */
#define PROG_XP_STEP 40                         /* even: the threshold formula halves it */
int progress_level_threshold(int level);        /* total XP needed to reach `level` (level 1 = 0) */

/* ---- upgrades (R5-R7) */
typedef enum {
    UP_PARRY_HEAL,      /* perfect parry heals */
    UP_SHOCK_TRAIL,     /* dash leaves a shock trail */
    UP_FINISHER_RAM,    /* finisher refunds extra RAM */
    UP_EXT_MAG,         /* bigger pistol magazine */
    UP_LONG_OD,         /* overdrive drains slower */
    UP_BULLET_REFLECT,  /* parried bullets fly back (GDD/COMBAT_SPEC 4.3 name) */
    UP_KILL_EXTEND,     /* kills during overdrive refill extra energy */
    UP_HEAVY_WAVE,      /* fully charged heavy releases a shock wave */
    UP_SHARP_EDGE,      /* +melee damage */
    UP_POISE_BREAKER,   /* +poise damage */
    UP_EXTRA_DASH,      /* +1 dash charge */
    UP_PLATING,         /* +max HP */
    UP_COUNT
} UpgradeId;

typedef enum { RAR_COMMON, RAR_RARE, RAR_EPIC } Rarity;
#define RARITY_W_COMMON 6                       /* R6: draw weight of each single upgrade */
#define RARITY_W_RARE   3
#define RARITY_W_EPIC   1

typedef struct {
    const char *name;   /* short HUD name */
    const char *desc;   /* one line for the offer card */
    Rarity rarity;
    int max_stacks;
} UpgradeDef;
extern const UpgradeDef g_upgrades[UP_COUNT];

#define PROG_OFFER_N 3
#define PROG_EMPTY_OFFER_CREDITS 50             /* R7: level-up with an exhausted pool */

/* ---- cyberware (R14-R17) */
typedef enum { SLOT_OPTIK, SLOT_KOERPER, SLOT_NERVEN, SLOT_COUNT } CyberSlot;
typedef enum {
    IMP_WEAKSPOT_OPTIK,  /* Optik: shows weak points, +crit */
    IMP_DATA_OPTIK,      /* Optik: RAM booster */
    IMP_SCYTHE_ARMS,     /* Koerper: arm blades (active ability) */
    IMP_SUBDERMAL,       /* Koerper: sub-dermal armor */
    IMP_OD_PHANTOM,      /* Nerven: overdrive core "Phantom": slower world, faster drain */
    IMP_REFLEX_TUNER,    /* Nerven: parry windows one frame wider */
    IMP_COUNT
} ImplantId;
#define IMP_NONE (-1)
#define PROG_CAPACITY 12                         /* R15 */

typedef struct {
    const char *name;
    const char *desc;
    CyberSlot slot;
    int cost;           /* capacity points */
    int price;          /* base merchant price in credits */
} ImplantDef;
extern const ImplantDef g_implants[IMP_COUNT];

/* ---- weapons (ids only; game/progress_flow.c maps them to the WeaponId of combat/weapons.h;
 * the PW_ prefix keeps both headers usable in one file) */
typedef enum { PW_KATANA, PW_PISTOL, PW_MELEE2, PW_RANGED2, PW_COUNT } ProgWeapon;

/* ---- loot (R8-R10) */
typedef enum { ITEM_NONE, ITEM_MEDKIT, ITEM_RAMCHIP, ITEM_IMPLANT, ITEM_WEAPON, ITEM_UPCHIP } ItemType;
typedef struct { uint8_t type; int8_t id; } ItemRef;
typedef struct {
    int credits;
    int ram;            /* RAM pickup (0 = none) */
    int hp;             /* HP pickup (0 = none) */
    ItemRef item;       /* rare: ITEM_WEAPON or ITEM_IMPLANT, else ITEM_NONE */
} Drop;
#define DROP_RAM 3
#define DROP_HP  15

/* ---- merchant (R11-R13) */
#define SHOP_SLOTS 4
#define MEDKIT_HEAL  40
#define RAMCHIP_RAM  5
typedef struct {
    ItemRef item[SHOP_SLOTS];
    int16_t price[SHOP_SLOTS];
    uint8_t sold[SHOP_SLOTS];
    uint8_t rerolls;    /* in this visit */
    uint8_t area;       /* run depth 0..; prices rise with it */
    uint8_t open;
} Shop;
typedef enum { BUY_OK, BUY_NO_CREDITS, BUY_SOLD, BUY_EMPTY, BUY_CLOSED } BuyResult;

/* ---- B21 vendors (R81-R95 in docs/PROGRESSION_SPEC.md 12): Chromeklinik, Waffenhaendler, Black
 * Market. Pure rules here (src/progress/vendor.c); the screens are game/progress_flow.c. */
#define IMP_TIER_MAX      2       /* R82: Mk I (0), Mk II (1), Mk III (2) */
#define PRICE_TIER_MK2    100
#define PRICE_TIER_MK3    180
#define CLINIC_CAP_BONUS  4       /* R84: once per run */
#define PRICE_CAPACITY    150
#define CLINIC_HEAL_MIN   10      /* R83: 1 CR per missing HP, at least this */
#define PRICE_DEALER_WEAPON 130   /* R86: the dealer is cheaper than the merchant (160) */
typedef enum { WM_EDGE, WM_IMPACT, WM_DRUM, WM_SPEEDLOADER, WM_HOLLOW, WM_COUNT } WeaponMod;   /* R87 */
typedef enum { CU_BERSERK, CU_ADRENALINE, CU_BLOODCODE, CU_COUNT } Curse;                    /* R89 */
typedef struct { const char *name; const char *desc; int price; } VendorWare;
extern const VendorWare g_wmods[WM_COUNT];
extern const VendorWare g_curses[CU_COUNT];
#define PRICE_BOX         70      /* R90: once per visit */
#define BOX_DUP_IMPLANT_CR 100
#define BOX_DUP_WEAPON_CR  80
#define BLOOD_HP_PER_RAM  4       /* R91: Blutcode pays missing RAM with HP */
#define SELL_COMMON       40      /* R92: one stack of an upgrade back for credits */
#define SELL_RARE         60
#define SELL_EPIC         90
typedef enum { VEND_OK, VEND_NO_CREDITS, VEND_OWNED, VEND_MAXED, VEND_NOT_OWNED, VEND_FULL_HP, VEND_USED, VEND_BAD } VendResult;
typedef enum { BOX_NOTHING, BOX_CREDITS, BOX_IMPLANT, BOX_WEAPON, BOX_UPCHIP } BoxOutcome;
/* ---- PlayerMods: everything above folded into numbers and flags (R18, R19)
 * Multipliers are fixed point, PM_ONE = x1.0. Bonuses are plain integers added to spec values. */
enum {
    PMF_PARRY_HEAL     = 1u << 0,   /* perfect parry heals parry_heal HP */
    PMF_SHOCK_TRAIL    = 1u << 1,   /* dash leaves a trail that hits for dash_trail_dmg */
    PMF_BULLET_REFLECT = 1u << 2,   /* parried projectiles fly back at the shooter */
    PMF_HEAVY_WAVE     = 1u << 3,   /* fully charged heavy sends a shock wave */
    PMF_WEAKSPOTS      = 1u << 4,   /* weak points visible; hits on them always crit (GDD 5.3) */
    PMF_ARM_BLADE      = 1u << 5,   /* cyberware ability on D-pad left: arm blade lunge */
    PMF_BLOOD_HACK     = 1u << 6,   /* B21 Blutcode: missing RAM of a hack is paid with HP (game side, R91) */
};
typedef struct {
    int32_t damage_mul;         /* melee and ranged damage */
    int32_t poise_dmg_mul;
    int32_t move_mul;
    int32_t od_gain_mul;        /* all overdrive refills */
    int32_t od_drain_mul;
    int32_t od_world_factor;    /* world time while the player is in overdrive; spec 8.1 = 0.25 */
    int32_t ram_regen_mul;      /* RAM regen speed (higher = faster) */
    int max_hp_bonus;
    int ram_max_bonus;
    int crit_pct_bonus;
    int armor_bonus;
    int pistol_mag_bonus;
    int dash_charge_bonus;
    int parry_window_bonus;     /* frames added to both parry windows (perfect 1-4, parry 5-10) */
    int parry_heal;             /* HP per perfect parry */
    int finisher_ram_bonus;     /* RAM on top of spec 5.5's +2 */
    int od_kill_bonus;          /* energy on top of spec 8.2's +10 for a kill inside overdrive */
    int dash_trail_dmg;
    int reload_pct;             /* B21 Schnelllader: reload this much faster (game side, R87) */
    uint32_t flags;
} PlayerMods;

/* caps (R19) */
#define PM_DAMAGE_MAX    (2 * PM_ONE)
#define PM_POISE_MAX     (2 * PM_ONE)
#define PM_MOVE_MIN      (PM_ONE * 80 / 100)
#define PM_MOVE_MAX      (PM_ONE * 130 / 100)
#define PM_DRAIN_MIN     (PM_ONE * 40 / 100)
#define PM_CRIT_MAX      50
#define PM_MAX_HP_MAX    100
#define PM_MAX_HP_MIN    (-50)    /* B21: a curse can lower the maximum (R89) */
#define PM_PARRY_WIN_MAX 2

/* ---- the whole run state */
typedef struct {
    int level;
    int xp;                       /* total XP in this run */
    int credits;
    int pending;                  /* level-ups (and upgrade chips) not yet turned into offers */
    uint8_t stacks[UP_COUNT];
    uint8_t offer[PROG_OFFER_N];
    uint8_t offer_n;              /* 0 = no offer on screen */
    uint8_t implants_owned;       /* bit per ImplantId */
    int8_t installed[SLOT_COUNT]; /* ImplantId or IMP_NONE */
    uint8_t weapons_owned;        /* bit per ProgWeapon */
    uint32_t rng_offer, rng_loot, rng_shop;   /* separate streams: loot never shifts offers */
    Shop shop;
    /* B21 vendors */
    uint8_t imp_tier[IMP_COUNT];  /* 0..IMP_TIER_MAX; only owned implants have one above 0 */
    uint8_t cap_bonus;            /* 0 or CLINIC_CAP_BONUS */
    uint8_t wmods;                /* bit per WeaponMod */
    uint8_t curses;               /* bit per Curse */
    uint8_t box_used;             /* mystery box bought in this vendor visit */
} Progress;

void progress_init(Progress *p, uint32_t seed);
uint32_t progress_rand(uint32_t *state);       /* xorshift32, never returns from a 0 state stuck */

/* XP. Returns the number of new levels. Each one adds to p->pending. */
int progress_add_xp(Progress *p, int xp);
int progress_on_kill(Progress *p, AiKind kind, int by_finisher);   /* XP for the kill (+finisher) */

/* Offers: turns one pending level-up into an offer of up to 3 different upgrades.
 * Returns the number offered (0 = pool exhausted: the level-up paid PROG_EMPTY_OFFER_CREDITS). */
int progress_roll_offer(Progress *p);         /* nothing pending: 0, no change */
int progress_pick(Progress *p, int index);     /* 1 = taken; clears the offer */

/* Loot */
Drop progress_roll_drop(Progress *p, AiKind kind);
void progress_collect(Progress *p, const Drop *d);   /* credits and items; RAM/HP are the game's */

/* Merchant */
void progress_shop_open(Progress *p, int area);
void progress_shop_close(Progress *p);
int  progress_shop_reroll_cost(const Progress *p);
int  progress_shop_reroll(Progress *p);       /* 1 = rerolled and paid */
BuyResult progress_shop_buy(Progress *p, int slot, ItemRef *got);

/* Cyberware */
typedef enum { CW_OK, CW_NOT_OWNED, CW_SLOT_TAKEN, CW_NO_CAPACITY, CW_BAD_ID, CW_EMPTY } CwResult;
int progress_capacity_used(const Progress *p);
CwResult progress_install(Progress *p, ImplantId id);
CwResult progress_remove(Progress *p, CyberSlot slot);   /* implant stays owned */
int progress_has_implant(const Progress *p, ImplantId id);   /* installed */
int progress_capacity(const Progress *p);                    /* PROG_CAPACITY + cap_bonus (B21) */
/* B21 clinic (R81): install, replacing what sits in the slot (capacity counted after the swap) */
CwResult progress_swap(Progress *p, ImplantId id);

/* ---- B21 vendors: every purchase checks first and changes nothing when it fails */
void vendor_visit(Progress *p);                              /* a new visit: the box is back */
int  vendor_tier_price(const Progress *p, int implant);      /* next tier, 0 = at Mk III or bad id */
VendResult vendor_upgrade_tier(Progress *p, int implant);    /* owned implants only */
int  vendor_heal_price(int hp, int hp_max);                  /* 0 = nothing to heal */
VendResult vendor_heal(Progress *p, int *hp, int hp_max);    /* to the maximum */
VendResult vendor_buy_capacity(Progress *p);
int  vendor_weapon_price(const Progress *p, int prog_weapon);   /* 0 = owned (equip for free) */
VendResult vendor_buy_weapon(Progress *p, int prog_weapon);
VendResult vendor_buy_mod(Progress *p, int mod);
VendResult vendor_buy_curse(Progress *p, int curse);
/* R90: pays PRICE_BOX, rolls p->rng_shop; *got is the item (ITEM_NONE for nothing / credits),
 * *credits what it paid out; returns VEND_OK and sets *outcome */
VendResult vendor_open_box(Progress *p, ItemRef *got, int *credits, BoxOutcome *outcome);
int  vendor_sell_price(int upgrade);
VendResult vendor_sell_upgrade(Progress *p, int upgrade);

/* Fold */
void progress_mods(const Progress *p, PlayerMods *out);

/* Save (R20): little-endian, first byte = version. */
#define PROG_SAVE_VERSION 2                       /* B21: +16 bytes for the vendor state */
#define PROG_SAVE_SIZE 80
int progress_serialize(const Progress *p, uint8_t *buf, int cap);     /* bytes written, 0 = too small */
int progress_deserialize(Progress *p, const uint8_t *buf, int len);  /* bytes read, 0 = rejected (p untouched) */

#endif
