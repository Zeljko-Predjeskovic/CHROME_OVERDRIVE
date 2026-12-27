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
#include "game/draw_city.h"
#include "time/room.h"

enum { OP_WAIT, OP_PRESS, OP_HOLD, OP_STICK, OP_BOT, OP_SHOT, OP_UNTIL, OP_SET, OP_CHECK, OP_END,
       OP_RUN, OP_ROOM, OP_PLACE, OP_CLEAR,     /* picture test (SHOTS, B19) */
       OP_INFIL, OP_ST_PLACE,
       OP_SPAWN,                                /* B20b: debug spawn of AiKind a in front of the player */
       OP_HUB,                                  /* B21: the hideout with seed a, the player between the stations */
       OP_TROOM,                                /* Z2: the time room starts (recording); a = 1: K1 future room */
       OP_CITY,                                 /* B23: city scene a (0 plaza, 1 alley, 2 docks, 3 behind a building, 4 Brick, 5 Vex) at minute b */
       OP_CITY_UI };                            /* B23 polish: city UI a (CityUi) on top of the scene, set up through the game's own calls */
enum { UI_DIALOGUE, UI_JOBCARD, UI_JOBBOARD, UI_PAUSE_MAP, UI_JOURNAL, UI_VENDOR };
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
    /* B23 (CITY_SPEC C33-C37): the open city by day and night, the alley, the docks, see-through.
     * Each scene is set twice: once to settle (animation, life), once right before the shot. */
    { OP_CITY, 0, 12 * 60, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_CITY, 0, 12 * 60, 0 }, { OP_WAIT, 2, 0, 0 }, { OP_SHOT, 0, 0, "s20_city_day" },
    { OP_CITY, 0, 23 * 60, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_CITY, 0, 23 * 60, 0 }, { OP_WAIT, 2, 0, 0 }, { OP_SHOT, 0, 0, "s21_city_night" },
    { OP_CITY, 1, 22 * 60, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_CITY, 1, 22 * 60, 0 }, { OP_WAIT, 2, 0, 0 }, { OP_SHOT, 0, 0, "s22_city_alley" },
    { OP_CITY, 2, 18 * 60 + 40, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_CITY, 2, 18 * 60 + 40, 0 }, { OP_WAIT, 2, 0, 0 }, { OP_SHOT, 0, 0, "s23_city_docks" },
    { OP_CITY, 3, 12 * 60, 0 }, { OP_WAIT, 20, 0, 0 }, { OP_CITY, 3, 12 * 60, 0 }, { OP_WAIT, 2, 0, 0 }, { OP_SHOT, 0, 0, "s24_city_seethrough" },
    /* B23 polish: the city's talk and menu screens (dialogue, job card, board, pause map, journal, vendor) */
    { OP_CITY, 5, 21 * 60, 0 }, { OP_WAIT, 10, 0, 0 }, { OP_CITY, 5, 21 * 60, 0 }, { OP_CITY_UI, UI_DIALOGUE, 0, 0 },
    { OP_WAIT, 70, 0, 0 }, { OP_SHOT, 0, 0, "s25_city_dialogue" },
    { OP_CITY, 5, 12 * 60, 0 }, { OP_CITY_UI, UI_JOBCARD, 0, 0 }, { OP_WAIT, 6, 0, 0 }, { OP_SHOT, 0, 0, "s26_city_jobcard" },
    { OP_CITY, 0, 12 * 60, 0 }, { OP_CITY_UI, UI_JOBBOARD, 0, 0 }, { OP_WAIT, 6, 0, 0 }, { OP_SHOT, 0, 0, "s27_city_jobboard" },
    { OP_CITY, 0, 20 * 60, 0 }, { OP_CITY_UI, UI_PAUSE_MAP, 0, 0 }, { OP_WAIT, 6, 0, 0 }, { OP_SHOT, 0, 0, "s28_city_pause_map" },
    { OP_CITY, 0, 20 * 60, 0 }, { OP_CITY_UI, UI_JOURNAL, 0, 0 }, { OP_WAIT, 6, 0, 0 }, { OP_SHOT, 0, 0, "s29_city_journal" },
    { OP_CITY, 4, 14 * 60, 0 }, { OP_WAIT, 10, 0, 0 }, { OP_CITY, 4, 14 * 60, 0 }, { OP_CITY_UI, UI_VENDOR, 0, 0 },
    { OP_WAIT, 6, 0, 0 }, { OP_SHOT, 0, 0, "s30_city_vendor" },
    /* Z2 (TIME_SPEC T15-T17): the time room recording, then inverted - the old self walks backwards */
    { OP_TROOM, 0, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_BOT, 0, 420, 0 }, { OP_SHOT, 0, 0, "s31_time_rec" },
    { OP_BOT, 0, 780, 0 }, { OP_STICK, 128 - 100, 128 + 60, 0 }, { OP_HOLD, 0, 50, 0 }, { OP_SHOT, 0, 0, "s32_time_inverted" },
    { OP_BOT, 0, 300, 0 }, { OP_SHOT, 0, 0, "s33_time_inverted_later" },
    /* K1 (TIME_SPEC 8.2): the future room - the future running backwards, then the real fight with fixpoints */
    { OP_TROOM, 1, 0, 0 }, { OP_STICK, 128 + 80, 128 + 40, 0 }, { OP_HOLD, 0, 40, 0 }, { OP_WAIT, 500, 0, 0 }, { OP_SHOT, 0, 0, "s34_future_preview" },
    { OP_WAIT, 680, 0, 0 }, { OP_SET, S_PLAYER_TOUGH, 0, 0 }, { OP_WAIT, 50, 0, 0 }, { OP_SHOT, 0, 0, "s35_future_become" },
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


#ifdef SHOTS
/* ---- B23 city scenes. CORE's district when it is there, else a small test district built here
 * (roads with sidewalks, crossings, a plaza, an alley, a park, water, buildings, people, lamps). */
static CityMap s_testCity;

static void tc_rect(int x0, int y0, int x1, int y1, int g) {
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) s_testCity.g[y][x] = (uint8_t)g;
}
static void tc_block(int x, int y, int w, int h, int height, int style, int roof, const char *sign) {
    CityBlock *b = &s_testCity.block[s_testCity.nblocks++];
    b->x = (int16_t)x; b->y = (int16_t)y; b->w = (int16_t)w; b->h = (int16_t)h;
    b->height = (uint16_t)height; b->style = (uint8_t)style; b->roof = (uint8_t)roof; b->sign = sign;
}
static void tc_ent(int kind, const char *id, float tx, float ty, const char *sprite, int target, int a) {
    CityEnt *e = &s_testCity.ent[s_testCity.nents++];
    memset(e, 0, sizeof(*e));
    e->kind = (uint8_t)kind; e->id = id; e->sprite = sprite; e->target = (uint8_t)target; e->a = (int16_t)a;
    e->x = (int16_t)(tx * CITY_TILE); e->y = (int16_t)(ty * CITY_TILE); e->hour_to = 24;
}
static const CityMap *test_city(void) {
    if (s_testCity.name) return &s_testCity;
    s_testCity.name = "render test district";
    tc_rect(50, 50, 112, 112, CG_SIDEWALK);
    tc_rect(50, 78, 112, 79, CG_ROAD);            /* a road along x, one along y, crossing */
    tc_rect(78, 50, 79, 112, CG_ROAD);
    tc_rect(76, 78, 76, 79, CG_CROSSWALK); tc_rect(81, 78, 81, 79, CG_CROSSWALK);
    tc_rect(78, 76, 79, 76, CG_CROSSWALK); tc_rect(78, 81, 79, 81, CG_CROSSWALK);
    tc_rect(83, 83, 96, 95, CG_PLAZA);
    tc_rect(60, 58, 63, 75, CG_ALLEY);
    tc_rect(64, 84, 74, 94, CG_PARK);
    tc_rect(50, 104, 112, 112, CG_WATER);
    tc_rect(50, 101, 77, 102, CG_SIDEWALK);
    tc_block(82, 62, 6, 8, 120, 0, 0, "neon_sign_c");
    tc_block(90, 64, 8, 6, 72, 1, 1, "neon_sign_e");
    tc_block(100, 60, 6, 10, 200, 2, 2, NULL);
    tc_block(83, 97, 7, 3, 40, 3, 3, NULL);
    tc_block(98, 84, 6, 8, 96, 4, 0, "neon_sign_c");
    tc_block(64, 62, 8, 7, 150, 5, 1, NULL);
    tc_block(54, 60, 5, 12, 88, 6, 2, "neon_sign_e");
    tc_block(66, 96, 9, 4, 30, 7, 3, NULL);
    tc_block(54, 84, 8, 6, 64, 2, 0, NULL);
    tc_block(100, 96, 8, 4, 48, 0, 1, NULL);
    tc_ent(CE_SPAWN, "spawn", 85, 82, NULL, 0, 0);
    tc_ent(CE_ENTRANCE, "hideout_door", 85, 70.5f, NULL, CT_HIDEOUT, 0);
    tc_ent(CE_JOBBOARD, "board_plaza", 88, 86, NULL, 0, 0);
    tc_ent(CE_NPC, "vex", 91, 88, "npc_fixer_s", 0, 0);
    tc_ent(CE_VENDOR, "mara", 94, 92, "npc_cyberdoc_s", CT_VENDOR, 0);
    tc_ent(CE_NPC, "rook", 61.5f, 64, "npc_rook_s", 0, 0);
    tc_ent(CE_ENTRANCE, "alley_gate", 61.5f, 58.5f, NULL, CT_RUN, 1);
    tc_ent(CE_ENTRANCE, "warehouse_dock", 70, 102, NULL, CT_INFIL, 0);
    tc_ent(CE_TERMINAL, "term_plaza", 95, 85, NULL, 0, 0);
    tc_ent(CE_CAMERA, "cam_plaza", 96, 83, NULL, 0, 0);
    tc_ent(CE_DOOR, "roof_door", 104, 70.5f, NULL, CT_WARP, 2);
    tc_ent(CE_SHARD, "shard_01", 86, 93, NULL, 0, 0);
    tc_ent(CE_SHARD, "shard_02", 62, 70, NULL, 0, 1);
    for (int k = 0; k < 9; k++) {                 /* street lamps along both sidewalks */
        tc_ent(CE_PROP, "lamp", 54.5f + (float)k * 7, 77.5f, "prop_streetlamp", 0, 0);
        tc_ent(CE_PROP, "lamp", 57.5f + (float)k * 7, 80.5f, "prop_streetlamp", 0, 0);
    }
    tc_ent(CE_PROP, "crate", 61, 72, "prop_crate_a", 0, 0);
    tc_ent(CE_PROP, "crate", 62.5f, 73, "prop_crate_a", 0, 0);
    tc_ent(CE_PROP, "crane", 90, 102.5f, "prop_crate_a", 0, 0);
    return &s_testCity;
}

static int ent_by_id(const CityMap *m, const char *id) {
    for (int i = 0; i < m->nents; i++) if (m->ent[i].id && strcmp(m->ent[i].id, id) == 0) return i;
    return -1;
}

static void city_scene(int which, int minute) {
    const CityMap *real = city_map(0), *m = real ? real : test_city();
    static int said;
    if (!said) { logf_("%d city %s %d %d\n", real ? "district from CORE" : "no district from CORE: render test district", 0, 0); said = 1; }
    if (g_g->mode != GAME_MODE_CITY) city_enter(g_g);
    g_g->mode = GAME_MODE_CITY;
    if (!g_g->city.map) g_g->city.map = m;
    m = g_g->city.map;
    /* without CORE's district there is no city_update either: game_update would run the arena's
     * fight on this frame (and clamp the player into the arena), so the scene is held paused */
    g_g->paused = real ? 0 : 1;
    g_g->dbg.open = 0;
    g_g->city.screen = CITY_SCR_NONE;
    g_g->city.dlg.active = 0;
    g_g->city.dlg.card = 0;
    g_g->city.jobboard = 0;
    g_g->pf.screen = PF_NONE;
    city_say(g_g, NULL);
    g_g->run.meta.city.minute = (uint16_t)minute;
    g_g->run.meta.city.frac = 0;
    float px = 0, py = 0;
    int e = -1;
    if (which == 0) { e = ent_by_id(m, "board_plaza"); if (e < 0) e = ent_by_id(m, "vex"); }
    if (which == 1) { e = ent_by_id(m, "rook"); if (e < 0) e = ent_by_id(m, "alley_gate"); }
    if (which == 2) e = ent_by_id(m, "warehouse_dock");
    if (which == 4) e = ent_by_id(m, "brick");
    if (which == 5) e = ent_by_id(m, "vex");
    if (e >= 0) {   /* the first free spot around the entity (Build 23: s22 stood inside a building) */
        static const float k_off[8][2] = { { 22, 30 }, { -22, 30 }, { -8, 30 }, { 30, -22 }, { -8, -30 }, { 0, 36 }, { 36, 0 }, { -36, 0 } };
        px = m->ent[e].x + k_off[0][0]; py = m->ent[e].y + k_off[0][1];
        for (int k = 0; real && k < 8; k++)
            if (!city_blocked(m, m->ent[e].x + k_off[k][0], m->ent[e].y + k_off[k][1], CITY_BODY_R)) { px = m->ent[e].x + k_off[k][0]; py = m->ent[e].y + k_off[k][1]; break; }
    }
    else city_spawn_point(m, &px, &py);
    if (which == 3) {   /* behind (on the -y side of) a tall building, near the middle of its face */
        int best = -1;
        for (int i = 0; i < m->nblocks; i++) {
            const CityBlock *b = &m->block[i];
            if (b->height < 64 || b->w < 3) continue;
            float x = ((float)b->x + (float)b->w / 2) * CITY_TILE, y = (float)b->y * CITY_TILE - 12;
            if (real && city_blocked(m, x, y, 6)) continue;
            if (best < 0 || b->height > m->block[best].height) best = i;
        }
        if (best >= 0) { px = ((float)m->block[best].x + (float)m->block[best].w / 2) * CITY_TILE; py = (float)m->block[best].y * CITY_TILE - 12; }
        logf_("%d city %s %d %d\n", "behind block", best, 0);
    }
    Actor *p = &g_g->cb.a[g_g->player];
    p->x = px; p->y = py;
    p->face_x = 0.7071f; p->face_y = 0.7071f;
    p->mx = p->my = 0;
    if (p->hp < p->hp_max) p->hp = p->hp_max;
    for (int i = 0; i < g_g->cb.n; i++)
        if (i != g_g->player && g_g->cb.a[i].alive) g_g->cb.a[i].hp = 0, g_g->cb.a[i].alive = 0;
    g_g->cam_x = px; g_g->cam_y = py;
    /* people and cars around the player, shown only while LIFE draws none */
    LifeSprite l[6] = {
        { "civ_a", px + 40, py + 12, 0, 0.0f, 1, 0 },
        { "civ_b", px - 34, py + 26, 0, 0.0f, 0, 0 },
        { "civ_c", px + 10, py - 44, 0, -1.5708f, 1, 0 },
        { "civ_d", px - 60, py - 10, 0, 3.1416f, 1, 0 },
        { "car_a", px + 70, py - 70, 0, 0.0f, 1, 1 },
        { "car_b", px - 90, py + 60, 0, 1.5708f, 1, 1 },
    };
    draw_city_test_life(l, 6);
}

/* B23 polish: a city screen on top of the scene, through the same calls the game makes */
static void city_ui(int ui) {
    Game *g = g_g;
    CityWorld *w = &g->run.meta.city;
    const CityMap *m = g->city.map;
    if (w->job >= 0) { jobs_drop(g); city_say(g, NULL); }
    g->paused = 0;                               /* the UI screens need city_update (typing, menus) */
    int vex = m ? ent_by_id(m, "vex") : -1, brick = m ? ent_by_id(m, "brick") : -1;
    switch (ui) {
    case UI_DIALOGUE: if (!dlg_start(g, "vex", vex)) logf_("%d city %s %d %d\n", "no dialogue vex", 0, 0); break;
    case UI_JOBCARD:  dlg_show_card(g, jobs_find("dock_codes"), -1); break;
    case UI_JOBBOARD: jobs_board_open(g); logf_("%d city %s %d %d\n", "board rows", g->city.board_n, 0); break;
    case UI_PAUSE_MAP:
    case UI_JOURNAL:
        jobs_accept(g, jobs_find("dock_codes"));
        world_rep_add(w, FAC_FIXERS, 25 - w->rep[FAC_FIXERS]);
        world_rep_add(w, FAC_STREET, 10 - w->rep[FAC_STREET]);
        world_rep_add(w, FAC_JACKALS, -40 - w->rep[FAC_JACKALS]);
        world_rep_add(w, FAC_MACHINE, -5 - w->rep[FAC_MACHINE]);
        world_flag_put(w, 0, 1); world_flag_put(w, 5, 1); world_flag_put(w, 8, 1);
        world_add_credits(w, 180 - (int)w->credits);
        world_set_shard(w, 0); world_set_shard(w, 2);
        city_say(g, NULL);
        g->city.screen = CITY_SCR_PAUSE;
        g->city.pause_tab = ui == UI_JOURNAL ? CITY_PAUSE_JOURNAL : CITY_PAUSE_MAP;
        g->city.title_armed = 0;
        break;
    case UI_VENDOR:
        world_add_credits(w, 260 - (int)w->credits);
        if (!city_open_vendor(g, "weapons")) logf_("%d city %s %d %d\n", "no vendor weapons", brick, 0);
        break;
    default: break;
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
#ifdef SHOTS
    case OP_TROOM: if (s->a) troom_start_future(g_g); else troom_start(g_g); g_pc++; break;
    case OP_CITY: city_scene(s->a, s->b); g_pc++; break;
    case OP_CITY_UI: city_ui(s->a); g_pc++; break;
#else
    case OP_TROOM: case OP_CITY: case OP_CITY_UI: g_pc++; break;
#endif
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
        if (g_g->mode == GAME_MODE_CITY) {   /* B23 (C37): the city's budget in this picture */
            DrawCityStats cs;
            char t[96];
            draw_city_stats(&cs);
            snprintf(t, sizeof(t), "tiles %d boxes %d sprites %d binds(prev) %d pagechanges %d items", cs.tiles, cs.boxes, cs.sprites,
                     cs.binds, cs.page_changes);
            logf_("%d city %s %d %d\n", t, cs.items, 0);
        }
    }
}
