/* TIME_SPEC Z2 (T15-T17): the time room. A fight in the arena (waves) is recorded for TR_FRAMES: every
 * figure, every bullet, every hit. Then the clock turns: the player plays on live, inverted, while the
 * whole recorded fight runs backwards around them - their old self walks away backwards, wounds come
 * before the blow, bullets fly from the wound into the gun. At t = 0 the loop is closed.
 * One true timeline (T10): the inverted player cannot change the recorded fight (interaction between
 * the two directions is T18 / Z4). Pure C, host-tested (tests/test_time_room.c). */
#ifndef TIME_ROOM_H
#define TIME_ROOM_H
#include "game/game.h"
#include "time/recorder.h"

/* a fresh arena fight, recording from t = 0 */
void troom_start(Game *g);
/* K1 (TIME_SPEC 8.2): the future room. The fight is computed first with the bot (the future self),
 * shown backwards (TR_INV, the player inverted), then played for real from the start (TR_FWD) with
 * every enemy the future self killed as a fixpoint; a missed one is a PARADOX (part 2 again) */
void troom_start_future(Game *g);
/* the future self's pad at t (tests): 0 = out of range */
int  troom_future_input(int t, unsigned *held, int *lx, int *ly);
/* end of every waves step while tr.phase != TR_OFF (game.c); 1 = skip the waves rules this step */
int  troom_step(Game *g);

/* recorded figure `slot` as the clock shows it now: TR_INV the recorded fight; TR_FWD (future room)
 * slot 0 only, the player's own inverted preview walking backwards: 1 = draw it. *flash: frames of its
 * hit flash (0 none). Dead figures are drawn as corpses for a second after death */
int  troom_ghost(const Game *g, int slot, Actor *a, AnimCtx *c, int *flash);
/* recorded bullets at the clock's t (TR_INV): x, y pairs; returns how many */
int  troom_bullets(const Game *g, float *xy, int max);
/* "REC 12.3" / "INV 07.1" / "LOOP CLOSED" ... for the HUD; "" when off */
void troom_hud(const Game *g, char *out, int n);

/* the recording, for tests and the log */
int  troom_rec_frame(int slot, int t, TimeFrame *out);
int  troom_damage_at(int t, int slot);   /* HP the slot lost by recorded events at t (hits, DoT; heals count negative) */
int  troom_rec_bytes(void);
#endif
