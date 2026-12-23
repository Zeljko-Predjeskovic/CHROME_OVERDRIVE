/* Build policies of the test bot (B17, R68 in docs/RUN_SPEC.md 12): which upgrade card it takes,
 * what it buys and installs, and the route through a run (R67). BOT_FIRST is the B15 behaviour
 * (first card, buy what it can afford); BOT_MELEE and BOT_GUN aim for two clearly different
 * builds so the gate test can check the Phase 2 gate "two clearly different builds".
 * Pure C, reads the game state only. */
#ifndef BOT_BUILD_H
#define BOT_BUILD_H
#include "progress/progress.h"
#include "combat/combat.h"

typedef enum { BOT_FIRST, BOT_MELEE, BOT_GUN, BOT_POLICY_COUNT } BotPolicy;

/* how much a policy wants something; 0 = not at all (never taken over a wanted one, never bought) */
int bot_upgrade_score(int policy, int upgrade);     /* UpgradeId */
int bot_implant_score(int policy, int implant);     /* ImplantId */
int bot_weapon_score(int policy, int prog_weapon);  /* ProgWeapon */
/* the offer card (index) the policy takes; BOT_FIRST: 0 */
int bot_offer_choice(int policy, const Progress *p);
/* 1 = the policy buys shop slot `slot` now (affordable, not sold, wanted) */
int bot_shop_wants(int policy, const Progress *p, const Actor *pl, int slot);
/* CYBERWARE tab: the implant row to press X on (install, or remove a worse one first), or -1 */
int bot_cyber_row(int policy, const Progress *p);

struct Game;
/* R67: the room the bot heads for: the nearest fight room not cleared yet, then (once all are
 * cleared, with credits to spend) the shop, then the exit. final_shop_done: the last shop visit is over */
int bot_route_target(const struct Game *g, int final_shop_done);
/* B21 (R95): the same, with a vendor only where the policy would buy something (bot_vendor_pick) */
int bot_route_target_policy(const struct Game *g, int final_shop_done, int policy);
/* B21 (R95): at a vendor (the room the player stands in): the row to press in tab *tab of its
 * screen (pf_vendor_rows), *square = 1 for [] (tier up); -1 = nothing more to do, leave.
 * Clinic: patch up when hurt, put the build's implants in, capacity when one does not fit, tiers
 * of the best one in. Weapons: the build weapon (buy or equip), then the build's mods. Black
 * market: the box with credits to spare; never a curse, never sells. BOT_FIRST: leaves. */
int bot_vendor_pick(int policy, const struct Game *g, int *tab, int *square);
/* the door of the current room on the shortest way to `target`, or -1 */
int bot_door_towards(const struct Game *g, int target);

#endif
