#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "autotest.h"
#include "audio/audio_psp.h"
#include "input.h"
#include "game/bot.h"
#include "game/run_flow.h"

enum { OP_WAIT, OP_PRESS, OP_HOLD, OP_STICK, OP_BOT, OP_SHOT, OP_UNTIL, OP_SET, OP_CHECK, OP_END,
       OP_RUN, OP_ROOM, OP_PLACE, OP_CLEAR,     /* picture test (SHOTS, B19) */
       OP_INFIL, OP_ST_PLACE,
       OP_SPAWN,                                /* B20b: debug spawn of AiKind a in front of the player */
       OP_HUB };                                /* B21: the hideout with seed a, the player between the stations */                 /* B20: Infiltration with seed a; player near guard 0 (a = 0) or camera 0 (a = 1) */
/* conditions for OP_UNTIL / OP_CHECK */
enum { C_LOCKED, C_PLAYER_ACTIVE, C_ENEMY_SIGNAL, C_PARRY_BANNER, C_OD_ACTIVE, C_STAGGER_NEAR,
       C_FINISHERS, C_KILLS, C_WAVE, C_DEAD, C_WAVE1_FRESH, C_PAUSED, C_NOT_PAUSED, C_PARRIES,
       C_MENU_OPEN, C_MENU_FROZEN, C_DEBUG_VIEW, C_SLOW, C_DEBUG_OFF, C_SOUND_PLAYED, C_SOUND_NONE_DROPPED, C_TESTER, C_SHOTS, C_AMMO, C_LASER, C_DRONE_LOW, C_RAZOR_ALIVE, C_OD_WARNING, C_RAZOR_OD, C_RAZOR_READING };
/* setters for OP_SET */
enum { S_OD_FULL, S_PLAYER_FRAIL, S_PLAYER_TOUGH, S_CLEAR_BELOW_4, S_MENU_ON_RAZOR, S_RAZOR_TOUGH };

typedef struct { int op, a, b; const char *name; } Step;

#define SQ PAD_SQUARE
#define TAP(b) { OP_PRESS, (b), 0, 0 }, { OP_WAIT, 1, 0, 0 }
#ifdef SHOTS
/* Picture test (B19): fixed scenes for checking the art in PPSSPP's software renderer; numbers
 * (time, memory) still come from the PSP. OP_ROOM a = RoomType, b = 1 needs pillars;
 * OP_PLACE a, b = player position in percent of the room's half sizes. */
static const Step k_script[] = {
    { OP_WAIT, 30, 0, 0 }, { OP_RUN, 4242, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_WAIT, 40, 0, 0 },
    { OP_CLEAR, 0, 0, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_SHOT, 0, 0, "s01_start" },
    { OP_ROOM, ROOM_SHOP, 0, 0 }, { OP_PLACE, 30, 20, 0 }, { OP_WAIT, 40, 0, 0 }, { OP_SHOT, 0, 0, "s02_shop" },
    { OP_PLACE, -70, -70, 0 }, { OP_WAIT, 30, 0, 0 }, { OP_SHOT, 0, 0, "s03_far_corner" },
    { OP_ROOM, ROOM_COMBAT, 1, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_CLEAR, 0, 0, 0 }, { OP_PLACE, 0, 0, 0 },
    { OP_WAIT, 30, 0, 0 }, { OP_SHOT, 0, 0, "s04_pillars" },
    { OP_ROOM, ROOM_ELITE, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_PLACE, 0, 30, 0 }, { OP_WAIT, 70, 0, 0 },
    { OP_SHOT, 0, 0, "s05_fight" }, { OP_BOT, 0, 90, 0 }, { OP_SHOT, 0, 0, "s06_fight_later" },
    /* B20b (V68): the swarm at full drone size, weaving */
    { OP_ROOM, ROOM_COMBAT, 1, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_CLEAR, 0, 0, 0 }, { OP_PLACE, 0, 30, 0 },
    { OP_SPAWN, AI_SWARM, 0, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_SHOT, 0, 0, "s10_swarm" },
    { OP_WAIT, 25, 0, 0 }, { OP_SHOT, 0, 0, "s11_swarm_later" },
    /* B21 (R93-R95): the three vendors, their rooms and screens (4248 has a clinic, 4242 the others) */
    { OP_RUN, 4248, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_ROOM, ROOM_CLINIC, 0, 0 }, { OP_PLACE, 0, -12, 0 },
    { OP_WAIT, 40, 0, 0 }, { OP_SHOT, 0, 0, "s13_clinic" },
    TAP(PAD_CROSS), { OP_WAIT, 4, 0, 0 }, { OP_SHOT, 0, 0, "s13b_clinic_screen" }, TAP(PAD_CIRCLE),
    { OP_RUN, 4242, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_ROOM, ROOM_WEAPONS, 0, 0 }, { OP_PLACE, 0, -12, 0 },
    { OP_WAIT, 40, 0, 0 }, { OP_SHOT, 0, 0, "s14_weapons" },
    TAP(PAD_CROSS), { OP_WAIT, 4, 0, 0 }, TAP(PAD_R), { OP_WAIT, 2, 0, 0 }, { OP_SHOT, 0, 0, "s14b_weapons_mods" }, TAP(PAD_CIRCLE),
    { OP_ROOM, ROOM_BLACKMARKET, 0, 0 }, { OP_PLACE, 0, -12, 0 }, { OP_WAIT, 40, 0, 0 }, { OP_SHOT, 0, 0, "s15_blackmarket" },
    TAP(PAD_CROSS), { OP_WAIT, 4, 0, 0 }, { OP_SHOT, 0, 0, "s15b_blackmarket_screen" }, TAP(PAD_CIRCLE),
    /* B20 Infiltration: a guard's cone in the maze, a camera's cone, the overview map (S19, S20) */
    { OP_INFIL, 777, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_ST_PLACE, 0, 0, 0 }, { OP_WAIT, 30, 0, 0 },
    { OP_SHOT, 0, 0, "s07_infil_guard_cone" },
    { OP_ST_PLACE, 1, 0, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_SHOT, 0, 0, "s08_infil_camera" },
    TAP(PAD_SELECT), { OP_WAIT, 6, 0, 0 }, { OP_SHOT, 0, 0, "s09_infil_map" }, TAP(PAD_SELECT),
    /* B21: the hideout (HUB_SPEC H2): room, stations, DATA counter, the prompt at the terminal */
    /* B21: the boss in the exit room, phase 1 */
    { OP_RUN, 4242, 0, 0 }, { OP_ROOM, ROOM_EXIT, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_PLACE, 0, 40, 0 },
    { OP_WAIT, 70, 0, 0 }, { OP_SHOT, 0, 0, "s16_boss" },
    { OP_HUB, 4242, 0, 0 }, { OP_WAIT, 40, 0, 0 }, { OP_SHOT, 0, 0, "s12_hub" },
    { OP_END, 0, 0, 0 },
};
#else
static const Step k_script[] = {
    { OP_WAIT, 40, 0, 0 }, { OP_SHOT, 0, 0, "01_arena" },
    TAP(PAD_CIRCLE), { OP_WAIT, 9, 0, 0 }, { OP_SHOT, 0, 0, "20_bullet_flight" },
    { OP_STICK, 128 + 90, 128 - 90, 0 }, { OP_HOLD, 0, 30, 0 }, { OP_SHOT, 0, 0, "02_walk" },
    { OP_PRESS, PAD_R, 0, 0 }, { OP_WAIT, 8, 0, 0 }, { OP_CHECK, C_LOCKED, 1, "r_locks_on" }, { OP_SHOT, 0, 0, "03_lock" },
    TAP(PAD_CIRCLE), { OP_WAIT, 4, 0, 0 }, { OP_SHOT, 0, 0, "18_shot" },
    { OP_CHECK, C_SHOTS, 2, "circle_shoots" }, { OP_CHECK, C_AMMO, 10, "two_rounds_used" },
    { OP_SET, S_PLAYER_TOUGH, 0, 0 },
    { OP_UNTIL, C_ENEMY_SIGNAL, 900, "enemy_signal" }, { OP_SHOT, 0, 0, "04_enemy_signal" },
    { OP_UNTIL, C_PLAYER_ACTIVE, 600, "player_swing" }, { OP_SHOT, 0, 0, "05_swing" },
    { OP_UNTIL, C_PARRY_BANNER, 2400, "parry" }, { OP_SHOT, 0, 0, "06_parry" },
    { OP_SET, S_OD_FULL, 0, 0 }, { OP_PRESS, PAD_L | PAD_R, 0, 0 }, { OP_WAIT, 3, 0, 0 }, { OP_SHOT, 0, 0, "26_od_activation" }, { OP_WAIT, 9, 0, 0 },
    { OP_CHECK, C_OD_ACTIVE, 1, "l_plus_r_overdrive" }, { OP_SHOT, 0, 0, "07_overdrive" },
    TAP(PAD_CIRCLE), { OP_WAIT, 10, 0, 0 }, { OP_SHOT, 0, 0, "19_od_shot" }, { OP_CHECK, C_SHOTS, 3, "shoots_in_overdrive" },
    { OP_UNTIL, C_STAGGER_NEAR, 2400, "stagger_near" }, { OP_SHOT, 0, 0, "08_finish_hint" },
    { OP_PRESS, SQ, 0, 0 }, { OP_WAIT, 10, 0, 0 }, { OP_SHOT, 0, 0, "09_finisher" },
    { OP_CHECK, C_FINISHERS, 1, "finisher_done" },
    /* debug tools: Select opens the menu; hitboxes and frame info on; speed 1/4 */
    TAP(PAD_SELECT), { OP_CHECK, C_MENU_OPEN, 1, "select_opens_debug_menu" },
    TAP(PAD_RIGHT), TAP(PAD_DOWN), TAP(PAD_RIGHT), TAP(PAD_DOWN), TAP(PAD_RIGHT), TAP(PAD_RIGHT),
    { OP_WAIT, 30, 0, 0 }, { OP_CHECK, C_MENU_FROZEN, 30, "menu_freezes_fight" }, { OP_SHOT, 0, 0, "14_debug_menu" },
    TAP(PAD_R), { OP_CHECK, C_MENU_FROZEN, 1, "r_steps_one_frame" },
    TAP(PAD_SELECT), { OP_CHECK, C_DEBUG_VIEW, 1, "hitboxes_and_info_on" }, { OP_CHECK, C_SLOW, 2, "slow_quarter" },
    { OP_UNTIL, C_ENEMY_SIGNAL, 4800, "enemy_signal_slow" }, { OP_SHOT, 0, 0, "15_hitboxes_slow" },
    { OP_WAIT, 24, 0, 0 }, { OP_SHOT, 0, 0, "16_hitboxes_active" },
    TAP(PAD_SELECT), TAP(PAD_LEFT), TAP(PAD_LEFT), TAP(PAD_UP), TAP(PAD_LEFT), TAP(PAD_UP), TAP(PAD_LEFT), TAP(PAD_SELECT),
    { OP_CHECK, C_DEBUG_OFF, 1, "debug_view_off" },
    { OP_BOT, 0, 1800, 0 }, { OP_SHOT, 0, 0, "10_later_wave" },
    { OP_CHECK, C_KILLS, 4, "bot_kills_4" }, { OP_CHECK, C_WAVE, 2, "reached_wave_2" }, { OP_CHECK, C_PARRIES, 1, "parried_once" },
    { OP_UNTIL, C_LASER, 2400, "gunslinger_laser_frozen" }, { OP_SHOT, 0, 0, "21_gunslinger_laser" },
    { OP_SET, S_PLAYER_TOUGH, 0, 0 },
    { OP_SET, S_CLEAR_BELOW_4, 0, 0 }, { OP_WAIT, 100, 0, 0 }, { OP_SET, S_CLEAR_BELOW_4, 0, 0 }, { OP_WAIT, 100, 0, 0 },
    { OP_SET, S_CLEAR_BELOW_4, 0, 0 }, { OP_WAIT, 100, 0, 0 }, { OP_CHECK, C_WAVE, 4, "reached_wave_4" },
    { OP_UNTIL, C_DRONE_LOW, 2400, "drone_flies_low" }, { OP_SHOT, 0, 0, "22_drone_low" },
    TAP(PAD_SELECT), { OP_SET, S_MENU_ON_RAZOR, 0, 0 }, TAP(PAD_CROSS), TAP(PAD_SELECT),
    { OP_CHECK, C_RAZOR_ALIVE, 1, "debug_spawns_razor" }, { OP_SET, S_RAZOR_TOUGH, 0, 0 },
    { OP_UNTIL, C_OD_WARNING, 2400, "razor_od_warning" }, { OP_SHOT, 0, 0, "23_razor_od_warning" },
    { OP_UNTIL, C_RAZOR_OD, 120, "razor_overdrive" }, { OP_WAIT, 20, 0, 0 }, { OP_SHOT, 0, 0, "24_razor_overdrive" },
    { OP_UNTIL, C_RAZOR_READING, 3600, "razor_blade_glows" }, { OP_SHOT, 0, 0, "25_razor_reading" },
    { OP_PRESS, PAD_START, 0, 0 }, { OP_WAIT, 4, 0, 0 }, { OP_CHECK, C_PAUSED, 1, "start_pauses" }, { OP_SHOT, 0, 0, "11_pause" },
    TAP(PAD_SELECT), { OP_CHECK, C_TESTER, 2, "select_in_pause_next_tester" }, { OP_SHOT, 0, 0, "17_tester_2" },
    { OP_PRESS, PAD_START, 0, 0 }, { OP_WAIT, 4, 0, 0 }, { OP_CHECK, C_NOT_PAUSED, 1, "start_resumes" },
    { OP_SET, S_PLAYER_FRAIL, 0, 0 }, { OP_UNTIL, C_DEAD, 2400, "player_dies" }, { OP_WAIT, 30, 0, 0 }, { OP_SHOT, 0, 0, "12_flatlined" },
    { OP_WAIT, 160, 0, 0 }, { OP_CHECK, C_WAVE1_FRESH, 1, "restart_wave_1" }, { OP_SHOT, 0, 0, "13_reboot" },
    { OP_CHECK, C_SOUND_PLAYED, 50, "sound_effects_played" }, { OP_CHECK, C_SOUND_NONE_DROPPED, 0, "sound_none_dropped" },
    { OP_END, 0, 0, 0 },
};
#endif

static Game *g_g;
static int g_pc, g_left, g_lx = 128, g_ly = 128, g_pass, g_fail, g_frame, g_parries, g_bestWave, g_bestKills;
static uint32_t g_menuFrame;
static unsigned g_prevHeld;
static char g_log[8192];
static int g_logN;

static void logf_(const char *fmt, const char *a, int b, int c) {
    char line[160];
    int n = snprintf(line, sizeof(line), fmt, g_frame, a, b, c);
    if (n > 0 && g_logN + n < (int)sizeof(g_log)) { memcpy(g_log + g_logN, line, (size_t)n); g_logN += n; }
}

static void write_bmp(const char *name) {
    void *top; int bw, fmt;
    sceDisplayGetFrameBuf(&top, &bw, &fmt, PSP_DISPLAY_SETBUF_NEXTFRAME);
    if (!top) return;
    const uint16_t *vram = (const uint16_t *)((uintptr_t)top | 0x40000000u);
    static uint8_t row[480 * 3];
    char path[64];
    snprintf(path, sizeof(path), "shots/%s.bmp", name);
    SceUID f = sceIoOpen(path, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
    if (f < 0) { logf_("%d shot open failed %s %d %d\n", name, f, 0); return; }
    uint8_t h[54] = { 'B', 'M' };
    uint32_t size = 54 + 480 * 272 * 3, w = 480, hh = 272;
    memcpy(h + 2, &size, 4);
    h[10] = 54; h[14] = 40;
    memcpy(h + 18, &w, 4); memcpy(h + 22, &hh, 4);
    h[26] = 1; h[28] = 24;
    sceIoWrite(f, h, 54);
    for (int y = 271; y >= 0; y--) {
        for (int x = 0; x < 480; x++) {
            uint32_t p = vram[y * bw + x], r = p & 31, gg = (p >> 5) & 63, b = p >> 11;
            row[x * 3 + 0] = (uint8_t)(b << 3 | b >> 2); row[x * 3 + 1] = (uint8_t)(gg << 2 | gg >> 4); row[x * 3 + 2] = (uint8_t)(r << 3 | r >> 2);
        }
        sceIoWrite(f, row, sizeof(row));
    }
    sceIoClose(f);
}

static int enemy_near(float dist, int need_stagger) { return bot_enemy_near(g_g, dist, need_stagger); }

static int cond(int c, int arg) {
    const Actor *p = &g_g->cb.a[g_g->player];
    switch (c) {
    case C_LOCKED: return (p->lock >= 0) == (arg != 0);
    case C_PLAYER_ACTIVE: return p->act >= ACT_LIGHT1 && p->act <= ACT_DASH_ATTACK && combat_phase(p) == 1;
    case C_ENEMY_SIGNAL: {
        int i = enemy_near(60, 0);
        return i >= 0 && g_g->cb.a[i].act == ACT_LIGHT1 && combat_phase(&g_g->cb.a[i]) == 0 && g_g->cb.a[i].frame > 6;
    }
    case C_PARRY_BANNER: return g_g->banner_frames > 38 && g_g->banner && strstr(g_g->banner, "PARRY");
    case C_OD_ACTIVE: return p->od_active;
    case C_STAGGER_NEAR: return enemy_near(28, 1) >= 0 && p->act == ACT_IDLE;
    case C_FINISHERS: return combat_count(&g_g->cb, EV_FINISHER) >= arg;
    case C_KILLS: return g_bestKills >= arg;   /* best in this run: a death resets the counters */
    case C_WAVE: return g_bestWave >= arg;
    case C_DEAD: return g_g->state == GS_DEAD;
    case C_WAVE1_FRESH: return g_g->state == GS_FIGHT && g_g->wave == 1 && p->hp == p->hp_max;
    case C_PAUSED: return g_g->paused;
    case C_NOT_PAUSED: return !g_g->paused;
    case C_PARRIES: return g_parries >= arg;
    case C_MENU_OPEN: if (g_g->dbg.open) g_menuFrame = g_g->cb.frame; return g_g->dbg.open;
    case C_MENU_FROZEN: return g_g->dbg.open && (int)(g_g->cb.frame - g_menuFrame) == (arg == 1 ? 1 : 0);
    case C_DEBUG_VIEW: return g_g->dbg.hitboxes && g_g->dbg.info;
    case C_SLOW: return g_g->dbg.slow == arg;
    case C_TESTER: return g_g->stats.tester == arg && g_g->paused && !g_g->dbg.open && g_g->wave == 1;
    case C_SHOTS: return combat_count(&g_g->cb, EV_SHOT) >= arg;
    case C_AMMO: return p->ammo == arg;
    case C_RAZOR_ALIVE: case C_OD_WARNING: case C_RAZOR_OD: case C_RAZOR_READING:
        for (int i = 0; i < g_g->cb.n; i++) {
            if (!g_g->cb.a[i].alive || g_g->ai.b[i].kind != AI_RAZOR) continue;
            if (c == C_RAZOR_ALIVE) return 1;
            if (c == C_OD_WARNING && ai_od_warning(&g_g->ai, i)) return 1;
            if (c == C_RAZOR_OD && g_g->cb.a[i].od_active) return 1;
            if (c == C_RAZOR_READING && ai_razor_reading(&g_g->ai, i)) return 1;
        }
        return 0;
    case C_DRONE_LOW:                   /* a guard drone sank after its shot */
        for (int i = 0; i < g_g->cb.n; i++)
            if (g_g->cb.a[i].alive && g_g->cb.a[i].hover && !combat_flies_high(&g_g->cb.a[i])) {
                float dx = g_g->cb.a[i].x - p->x, dy = g_g->cb.a[i].y - p->y;   /* on screen, near the player */
                if (dx * dx + dy * dy < 130 * 130) return 1;
            }
        return 0;
    case C_LASER:                       /* a Gunslinger's laser in its frozen last frames */
        for (int i = 0; i < g_g->cb.n; i++)
            if (g_g->cb.a[i].alive && combat_aim_locked(&g_g->cb.a[i])) return 1;
        return 0;
    case C_SOUND_PLAYED: return (int)audio_played() >= arg;
    case C_SOUND_NONE_DROPPED: return audio_dropped() == 0;
    case C_DEBUG_OFF: return !g_g->dbg.open && !g_g->dbg.hitboxes && !g_g->dbg.info && g_g->dbg.slow == 0;
    }
    return 0;
}

#ifdef SHOTS
/* B20: the player on a floor tile about `dist` E from (x, y) in direction a (radians), or the
 * nearest free tile around that point */
static void st_place(float x, float y, float a, float dist) {
    const StMap *m = &g_g->sf.st.map;
    float px = x + cosf(a) * dist, py = y + sinf(a) * dist;
    for (int r = 0; r <= 6; r++)
        for (int dy = -r; dy <= r; dy++)
            for (int dx = -r; dx <= r; dx++) {
                float qx = px + (float)dx * ST_TILE, qy = py + (float)dy * ST_TILE;
                if (st_blocked(m, qx, qy)) continue;
                Actor *p = &g_g->cb.a[g_g->player];
                p->x = qx; p->y = qy;
                g_g->sf.ox[g_g->player] = qx; g_g->sf.oy[g_g->player] = qy;
                g_g->cam_x = (qx + x) / 2; g_g->cam_y = (qy + y) / 2;
                return;
            }
}
#endif

static Bot g_botState;
static unsigned bot(int *lx, int *ly) { return bot_play(&g_botState, g_g, lx, ly); }

void autotest_init(Game *g) { g_g = g; sceIoMkdir("shots", 0777); }

int autotest_input(unsigned *held, unsigned *pressed, int *lx, int *ly) {
    g_frame++;
    unsigned h = 0;
    *lx = 128; *ly = 128;
    if (g_g->wave > g_bestWave) g_bestWave = g_g->wave;
    if (g_g->kills > g_bestKills) g_bestKills = g_g->kills;
    for (int k = 0; k < g_g->cb.nev; k++) if (g_g->cb.ev[k].type == EV_PARRY || g_g->cb.ev[k].type == EV_PERFECT_PARRY) g_parries++;

    const Step *s = &k_script[g_pc];
    switch (s->op) {
    case OP_WAIT:
        if (g_left == 0) g_left = s->a;
        if (--g_left == 0) g_pc++;
        break;
    case OP_PRESS: h = (unsigned)s->a; g_pc++; break;
    case OP_STICK: g_lx = s->a; g_ly = s->b; g_pc++; break;
    case OP_HOLD:
        if (g_left == 0) g_left = s->b;
        h = (unsigned)s->a; *lx = g_lx; *ly = g_ly;
        if (--g_left == 0) { g_pc++; g_lx = g_ly = 128; }
        break;
    case OP_BOT:
        if (g_left == 0) g_left = s->b;
        h = bot(lx, ly);
        if (--g_left == 0) g_pc++;
        break;
    case OP_UNTIL:
        if (g_left == 0) g_left = s->b;
        if (cond(s->a, 1)) { logf_("%d until %s ok %d %d\n", s->name, g_left, 0); g_left = 0; g_pc++; break; }
        if (--g_left == 0) { g_fail++; logf_("%d TEST %s FAIL (timeout) %d %d\n", s->name, 0, 0); g_pc++; break; }
        h = bot(lx, ly);
        if (s->a == C_STAGGER_NEAR && enemy_near(40, 1) >= 0) h = 0;   /* keep the finisher for the shot */
        break;
    case OP_SET: {
        Actor *p = &g_g->cb.a[g_g->player];
        if (s->a == S_OD_FULL) { p->od = 100 * FX_ONE; p->od_cooldown = 0; }
        if (s->a == S_PLAYER_TOUGH) { p->hp_max = p->hp = 400; }
        if (s->a == S_PLAYER_FRAIL) { p->hp = 1; }
        if (s->a == S_RAZOR_TOUGH)   /* only so it lives long enough for the pictures */
            for (int i = 0; i < g_g->cb.n; i++)
                if (g_g->cb.a[i].alive && g_g->ai.b[i].kind == AI_RAZOR) g_g->cb.a[i].hp = g_g->cb.a[i].hp_max = 3000;
        if (s->a == S_MENU_ON_RAZOR) { g_g->dbg.sel = DBG_SPAWN; g_g->dbg.spawn = 3; }   /* then X spawns it */
        if (s->a == S_CLEAR_BELOW_4 && g_g->wave < 4)   /* skip ahead to the first wave with a drone */
            for (int i = 0; i < g_g->cb.n; i++)
                if (i != g_g->player && g_g->cb.a[i].alive) g_g->cb.a[i].hp = 0, g_g->cb.a[i].alive = 0;
        g_pc++;
        break;
    }
    case OP_CHECK: {
        int ok = cond(s->a, s->b);
        if (ok) g_pass++; else g_fail++;
        logf_(ok ? "%d TEST %s PASS %d %d\n" : "%d TEST %s FAIL %d %d\n", s->name, 0, 0);
        g_pc++;
        break;
    }
    case OP_SHOT: g_pc++; break;   /* taken after this frame is drawn */
    case OP_RUN: run_start(g_g, (uint32_t)s->a); g_pc++; break;
    case OP_ROOM: {
        int r = run_find_room(g_g, s->a, s->b);
        if (r < 0 && s->b) r = run_find_room(g_g, s->a, 0);
        logf_("%d room %s %d %d\n", "type", s->a, r);
        if (r >= 0) run_debug_enter(g_g, r);
        g_pc++;
        break;
    }
    case OP_PLACE: {
        const Room *r = &g_g->run.map.room[g_g->run.room];
        Actor *p = &g_g->cb.a[g_g->player];
        p->x = (float)r->hw * (float)s->a / 100.0f; p->y = (float)r->hh * (float)s->b / 100.0f;
        g_g->cam_x = p->x; g_g->cam_y = p->y;
        g_pc++;
        break;
    }
#ifdef SHOTS
    case OP_INFIL: sf_start(g_g, (uint32_t)s->a); g_pc++; break;
    case OP_ST_PLACE: {
        const Stealth *st = &g_g->sf.st;
        if (s->a == 0 && st->map.ng > 0 && st->g[0].actor >= 0) {   /* behind guard 0: its cone ahead of it */
            const Actor *e = &g_g->cb.a[st->g[0].actor];
            st_place(e->x, e->y, st->g[0].face + 3.14159265f, 56);
        } else if (s->a == 1 && st->map.ncam > 0) {                  /* in front of camera 0, inside its sweep */
            st_place(st->map.cam[0].x, st->map.cam[0].y, st->map.cam[0].base, 70);
        }
        g_pc++;
        break;
    }
#else
    case OP_INFIL: case OP_ST_PLACE: g_pc++; break;
#endif
    case OP_HUB: {
        g_g->run.meta.data = 240;                 /* something to show in the counter (never saved: AUTOTEST) */
        hub_enter(g_g, (uint32_t)s->a);
        Actor *p = &g_g->cb.a[g_g->player];
        p->x = g_hub_stations[HUB_ST_MISSION].x + 4; p->y = g_hub_stations[HUB_ST_MISSION].y + 26;
        g_g->cam_x = -10; g_g->cam_y = -20;
        g_pc++;
        break;
    }
    case OP_SPAWN:
        game_debug_spawn(g_g, (AiKind)s->a);
        g_pc++;
        break;
    case OP_CLEAR:
        for (int i = 0; i < g_g->cb.n; i++)
            if (i != g_g->player && g_g->cb.a[i].alive) g_g->cb.a[i].hp = 0, g_g->cb.a[i].alive = 0;
        g_pc++;
        break;
    case OP_END: {
        char tail[160];
        int n = snprintf(tail, sizeof(tail), "TESTS pass=%d fail=%d\nEND frame=%d best wave=%d best kills=%d parries=%d\n",
                         g_pass, g_fail, g_frame, g_bestWave, g_bestKills, g_parries);
        if (n > 0 && g_logN + n < (int)sizeof(g_log)) { memcpy(g_log + g_logN, tail, (size_t)n); g_logN += n; }
        SceUID f = sceIoOpen("shots/autotest.log", PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (f >= 0) { sceIoWrite(f, g_log, (SceSize)g_logN); sceIoClose(f); }
        return 0;
    }
    }
    *pressed = h & ~g_prevHeld;
    *held = h;
    g_prevHeld = h;
    return 1;
}

void autotest_shot(const char *name) { write_bmp(name); logf_("%d shot %s %d %d\n", name, 0, 0); }

void autotest_after_draw(void) {
    static int last = -1;
    if (g_pc > 0 && k_script[g_pc - 1].op == OP_SHOT && last != g_pc) {
        last = g_pc;
        write_bmp(k_script[g_pc - 1].name);
        logf_("%d shot %s %d %d\n", k_script[g_pc - 1].name, 0, 0);
    }
}
