/* CHROME//OVERDRIVE - PSP entry point.
 *
 * Build 2: the graybox arena (prototype 1a). Boot checks memory and benchmarks the combat core
 * (16 fighters, 3600 frames, into log.txt), then the arena runs at 60 Hz: pad -> game_update
 * (input, AI, combat) -> draw -> GE. Every 600 frames the RAM log gets the frame costs. */
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include "core/framerate.h"
#include "audio/audio_psp.h"
#include <pspdebug.h>
#include <psppower.h>
#include <string.h>
#include <stdlib.h>
#include "core/log.h"
#include "core/log_file.h"
#include "core/budget.h"
#include "core/sleep_save.h"
#include "core/meta_file.h"
#include "core/save_queue.h"
#include "combat/combat.h"
#include "gfx.h"
#include "input.h"
#include "game/game.h"
#include "game/draw_sprites.h"
#include "game/draw.h"
#include "game/title.h"
#include "game/music_pick.h"
#include "game/draw_hub.h"
#include "game/draw_city.h"
#include "time/selftest.h"
#ifdef AUTOTEST
#include "autotest.h"
#endif

#define BUILD_NUMBER 26

PSP_MODULE_INFO("CHROME", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-4096);
PSP_HEAP_THRESHOLD_SIZE_KB(4096);

static volatile int g_running = 1;
static SaveRequest g_sleepSave;

_Static_assert((unsigned)PWR_POWER_SWITCH == PSP_POWER_CB_POWER_SWITCH && PWR_STANDBY == PSP_POWER_CB_STANDBY &&
               PWR_RESUMING == PSP_POWER_CB_RESUMING && PWR_SUSPENDING == PSP_POWER_CB_SUSPENDING,
               "sleep_save.h power flags");

static int exit_cb(int a, int b, void *c) { (void)a; (void)b; (void)c; g_running = 0; return 0; }

/* before sleep: ask the main loop to save the log, wait for it at most 300 ms */
static int power_cb(int unknown, int flags, void *arg) {
    (void)unknown; (void)arg;
    if (!power_event_is_sleep((unsigned)flags)) return 0;
    save_request(&g_sleepSave);
    for (int waited = 0; !save_request_done(&g_sleepSave) && g_running && waited < 300; waited += 10)
        sceKernelDelayThread(10 * 1000);
    return 0;
}

static int cb_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    sceKernelRegisterExitCallback(sceKernelCreateCallback("exit_cb", exit_cb, NULL));
    scePowerRegisterCallback(-1, sceKernelCreateCallback("power_cb", power_cb, NULL));
    sceKernelSleepThreadCB();
    return 0;
}

/* B24: the meta save runs on its own low-priority thread (core/save_queue.h): Build 23 froze for
 * 8-9 vblanks on every save, and the city saves every 60 s. Without the thread: the old direct save. */
static SaveQueue g_saveQ;
static SceUID g_saveSema = -1;
static int g_saveThread;

static int save_thread(SceSize args, void *argp) {
    (void)args; (void)argp;
    for (;;) {
        sceKernelWaitSema(g_saveSema, 1, 0);
        if (save_queue_take(&g_saveQ)) save_queue_finish(&g_saveQ, meta_file_save(&g_saveQ.snap));
    }
    return 0;
}

__attribute__((unused)) static void save_thread_start(void) {
    save_queue_init(&g_saveQ);
    g_saveSema = sceKernelCreateSema("meta_save", 0, 0, 1, 0);
    int th = g_saveSema >= 0 ? sceKernelCreateThread("meta_save", save_thread, 0x30, 0x4000, 0, 0) : -1;
    g_saveThread = th >= 0 && sceKernelStartThread(th, 0, 0) >= 0;
    LOG_I("meta save thread %s", g_saveThread ? "running" : "missing: saves in the main loop");
}

static void meta_saved_log(int n, const MetaState *m) {
    LOG_I("meta saved (%d): %u runs, %u infiltrations, %u kills, %u DATA, %d tiers", n, (unsigned)m->runs,
          (unsigned)m->infil_runs, (unsigned)m->total_kills, (unsigned)m->data, hub_tiers_owned(m));
}

/* hands a dirty meta state to the save thread; 1 = taken (or written right here) */
static int meta_save_offer(const MetaState *m) {
    if (!g_saveThread) { meta_saved_log(meta_file_save(m), m); return 1; }
    if (!save_queue_offer(&g_saveQ, m)) return 0;
    sceKernelSignalSema(g_saveSema, 1);
    return 1;
}


#ifndef RELEASE
/* TIME_SPEC Z1 (T36): debug menu TIME SELFTEST. One frame shows RUNNING, then the test blocks for a
 * few seconds (one minute of a run, simulated twice) and writes OK or FAIL back into the menu */
static int time_selftest_log(void) {
    LOG_I("time selftest: start (run seed %u, %d frames twice, melee bot)", TIME_SELFTEST_SEED, TIME_SELFTEST_FRAMES);
    unsigned t0 = sceKernelGetSystemTimeLow();
    TimeSelftest r;
    time_selftest(&r, sceKernelGetSystemTimeLow);
    unsigned ms = (sceKernelGetSystemTimeLow() - t0) / 1000u;
    if (r.ok)
        LOG_I("time selftest: OK - the PSP repeats itself; digest %08x, Mac %08x (%s), %u ms", (unsigned)r.hash,
              (unsigned)TIME_GOLDEN, r.same_as_mac ? "same" : "different", ms);
    else
        LOG_E("time selftest: FAIL at frame %d (%s); digest %08x, Mac %08x, %u ms", r.bad_frame,
              r.bad_field ? r.bad_field : "?", (unsigned)r.hash, (unsigned)TIME_GOLDEN, ms);
    LOG_I("time recorder: %d frames in %u bytes (%u.%02u a frame), 3 figures backwards %u ns a frame (T31: <= 300000)",
          r.rec_frames, (unsigned)r.rec_bytes, r.rec_frames ? (unsigned)(r.rec_bytes * 100u / (unsigned)r.rec_frames) / 100u : 0u,
          r.rec_frames ? (unsigned)(r.rec_bytes * 100u / (unsigned)r.rec_frames) % 100u : 0u, r.back3_ns);
    return r.ok;
}
static __attribute__((unused)) void time_selftest_poll(Game *g) {
    static int shown;
    if (g->dbg.timetest != DBG_TT_ASKED) { shown = 0; return; }
    if (!shown++) return;
    g->dbg.timetest = time_selftest_log() ? DBG_TT_OK : DBG_TT_FAIL;
    shown = 0;
}
#endif

static void meta_save_poll(void) {
    int n;
    if (save_queue_collect(&g_saveQ, &n)) meta_saved_log(n, &g_saveQ.snap);
}

/* before sleep and exit: let the save under way finish (and send a last dirty state) */
__attribute__((unused)) static void meta_save_flush(int *dirty, const MetaState *m, int max_ms) {
    for (int waited = 0; g_saveThread && waited < max_ms; waited += 5) {
        meta_save_poll();
        if (*dirty && meta_save_offer(m)) *dirty = 0;
        if (!*dirty && save_queue_idle(&g_saveQ)) return;
        sceKernelDelayThread(5 * 1000);
    }
    if (*dirty && !g_saveThread) { meta_save_offer(m); *dirty = 0; }
}

/* relative paths (log.txt) resolve next to the EBOOT */
static void chdir_to_eboot(const char *argv0) {
    char dir[256];
    if (!argv0) return;
    strncpy(dir, argv0, sizeof(dir) - 1);
    dir[sizeof(dir) - 1] = 0;
    char *slash = strrchr(dir, '/');
    if (!slash) return;
    *slash = 0;
    sceIoChdir(dir);
    meta_file_set_dir(dir);   /* B21: the save files get full paths (sceIoRename) */
}

/* the CPU clock really running (ARK can run at another clock than the getters report) */
/* Same loop as B1/B2: its time on the PSP-3000 at stock clock is the reference (core/framerate.h).
 * Best of 3 runs, so a thread switch does not count. */
static void log_stats_minute(const PlayStats *st, int m) {
    char line[LOG_LINE_MAX];
    stats_minute_line(st, m, line, sizeof(line));
    LOG_I("%s", line);
}

/* the minute that was still running, then the summary */
static void log_stats_end(const PlayStats *st) {
    char line[LOG_LINE_MAX];
    if (st->frames % STATS_FRAMES_PER_MIN) {
        int m = st->frames / STATS_FRAMES_PER_MIN;
        log_stats_minute(st, m < STATS_MINUTES ? m : STATS_MINUTES - 1);
    }
    stats_summary(st, line, sizeof(line));
    LOG_I("%s", line);
}

static unsigned clock_loop_us(void) {
    unsigned best = ~0u;
    for (int r = 0; r < 3; r++) {
        unsigned t0 = sceKernelGetSystemTimeLow();
        volatile unsigned n = 0;
        for (unsigned i = 0; i < 3000000; i++) n += i;
        unsigned us = sceKernelGetSystemTimeLow() - t0;
        if (us < best) best = us;
    }
    return best;
}

/* Heap the game can use. The 64 MB models give the game far more than a PSP-1000; the city
 * streaming planned for later needs it. Probe in 1 MB steps; the volatile touch keeps the
 * compiler from deleting the malloc/free pair. */
#define HEAP_NEEDED (24u * 1024 * 1024)
static size_t heap_available(void) {
    size_t lo = 0, hi = 64u * 1024 * 1024;
    while (hi - lo > 1024 * 1024) {
        size_t mid = lo + (hi - lo) / 2;
        volatile char *p = malloc(mid);
        if (p) { p[0] = 1; p[mid - 1] = 1; free((void *)p); lo = mid; } else hi = mid;
    }
    return lo;
}

/* ---- combat benchmark: 16 actors in two teams, pseudo-random inputs, 3600 steps */
static Combat g_bench;
static Intent g_in[CB_MAX_ACTORS];

typedef struct { unsigned avg_us_x100, worst_us; uint32_t hash; int alive; } BenchResult;

static BenchResult combat_benchmark(void) {
    combat_init(&g_bench);
    for (int i = 0; i < CB_MAX_ACTORS; i++) {
        int team = i & 1;
        combat_add(&g_bench, team ? &g_punk_knife : &g_katana, team, 400, 60,
                   (float)(i % 4) * 24.0f, (float)(i / 4) * 24.0f);
        g_bench.a[i].od = 100 * FX_ONE;
    }
    uint32_t r = 12345;
    unsigned total = 0, worst = 0;
    for (int f = 0; f < 3600; f++) {
        for (int i = 0; i < g_bench.n; i++) {
            r = r * 1103515245u + 12345u;
            uint16_t b = (uint16_t)((r >> 16) & 0x2F);
            g_in[i].pressed = (uint16_t)(b & ~g_in[i].held);
            g_in[i].held = b;
            g_in[i].mx = (float)((int)((r >> 8) & 7) - 3) / 3.0f;
            g_in[i].my = (float)((int)((r >> 11) & 7) - 3) / 3.0f;
        }
        unsigned t0 = sceKernelGetSystemTimeLow();
        combat_step(&g_bench, g_in);
        unsigned us = sceKernelGetSystemTimeLow() - t0;
        total += us;
        if (us > worst) worst = us;
    }
    BenchResult res = { total * 100 / 3600, worst, combat_hash(&g_bench), 0 };
    for (int i = 0; i < g_bench.n; i++) res.alive += g_bench.a[i].alive;
    return res;
}

_Static_assert((unsigned)PAD_SQUARE == (unsigned)PSP_CTRL_SQUARE && (unsigned)PAD_TRIANGLE == (unsigned)PSP_CTRL_TRIANGLE && (unsigned)PAD_CROSS == (unsigned)PSP_CTRL_CROSS &&
               (unsigned)PAD_CIRCLE == (unsigned)PSP_CTRL_CIRCLE && (unsigned)PAD_L == (unsigned)PSP_CTRL_LTRIGGER && (unsigned)PAD_R == (unsigned)PSP_CTRL_RTRIGGER &&
               (unsigned)PAD_START == (unsigned)PSP_CTRL_START && (unsigned)PAD_SELECT == (unsigned)PSP_CTRL_SELECT && (unsigned)PAD_UP == (unsigned)PSP_CTRL_UP,
               "input.h button bits");

static Game g_game;

int main(int argc, char **argv) {
    int th = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0x1000, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    chdir_to_eboot(argc > 0 ? argv[0] : 0);
    scePowerSetClockFrequency(333, 333, 166);

    log_init(BUILD_NUMBER);
    unsigned loop_us = clock_loop_us();
    LOG_I("boot: clock reported %d MHz; timed loop %u us = about %d MHz (90900 us = 333 on the PSP-3000)",
          scePowerGetCpuClockFrequency(), loop_us, fr_mhz_from_loop_us(loop_us));

    Budget b;
    budget_init(&b);
    budget_need(&b, "heap", HEAP_NEEDED, heap_available());
    budget_need(&b, "outside heap", 1024 * 1024, sceKernelMaxFreeMemSize());
    LOG_I("memory budget %s", budget_ok(&b) ? "ok" : "SHORT");
    for (int i = 0; i < b.n; i++)
        LOG_I("  %s %s: need %u KB, have %u KB", b.line[i].ok ? "ok" : "SHORT", b.line[i].what,
              (unsigned)(b.line[i].need / 1024), (unsigned)(b.line[i].have / 1024));
    if (!budget_ok(&b)) {   /* say what to fix instead of crashing later */
        pspDebugScreenInit();
        pspDebugScreenPrintf("CHROME//OVERDRIVE build %d\n\nNot enough memory.\n", BUILD_NUMBER);
        for (int i = 0; i < b.n; i++)
            pspDebugScreenPrintf("  %-13s have %u KB, need %u KB\n", b.line[i].what,
                                 (unsigned)(b.line[i].have / 1024), (unsigned)(b.line[i].need / 1024));
        pspDebugScreenPrintf("\nIs the 64 MB setting of the CFW on? Press HOME to quit.\n");
        log_save_file();
        while (g_running) sceDisplayWaitVblankStart();
        sceKernelExitGame();
        return 0;
    }

    BenchResult r = combat_benchmark();
    LOG_I("combat bench 16 actors 3600 frames: avg %u.%02u us, worst %u us, hash %08x, alive %d",
          r.avg_us_x100 / 100, r.avg_us_x100 % 100, r.worst_us, (unsigned)r.hash, r.alive);

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    gfx_init();
    draw_init();
    draw_sprites_init();   /* B18: chrome.pak; graybox without it */
    game_init(&g_game);
#if defined(AUTOTEST) && !defined(RELEASE)
    time_selftest_log();   /* Z1: the picture test logs it once (PPSSPP: does it run - yes/no) */
#endif
#ifdef AUTOTEST
    autotest_init(&g_game);
#else
    {   /* B14: meta progression from the Memory Stick; B21: save version 2, backup, migration */
        static const char *const k_from[] = { "fresh", "meta.sav", "meta.tmp (unfinished save)", "meta.bak (meta.sav broken)" };
        int migrated = 0;
        int from = meta_file_load(&g_game.run.meta, &migrated);
        const MetaState *mt = &g_game.run.meta;
        LOG_I("meta: %s%s, %u kills, %u runs, %u won, unlocks %x", k_from[from & 3], migrated ? ", older version migrated" : "",
              (unsigned)mt->total_kills, (unsigned)mt->runs, (unsigned)mt->wins, (unsigned)mt->unlocks);
        LOG_I("meta: %u DATA (%u earned), %u infiltrations, %d upgrade tiers", (unsigned)mt->data, (unsigned)mt->data_total,
              (unsigned)mt->infil_runs, hub_tiers_owned(mt));
    }
    save_thread_start();
#endif
    int ar = audio_start();
    if (ar < 0) LOG_I("audio: start failed %08x, the game runs without sound", (unsigned)ar);
    else LOG_I("audio: synth on channel 0, %d effect voices, music %d voices x 2 decks", SYNTH_VOICES, MUSIC_VOICES);
    log_save_file();

    DrawStats st = { 0, 0, 0, BUILD_NUMBER, 0 };
    unsigned prev = 0, sumU = 0, sumD = 0, sumG = 0, worstU = 0, worstD = 0, frames = 0, loop_frame = 0;
    FrameRate fr_log = { 0 }, fr_hud = { 0 };
    while (g_running) {   /* B21: title -> hideout -> missions -> hideout ... */
    {   /* B19: title screen until Start or X (the picture test takes one shot of it) */
#ifndef AUTOTEST
        unsigned tprev = 0xFFFF;   /* a button already held (boot, the report's X) does not skip the title */
#endif
        for (uint32_t tf = 0; g_running; tf++) {
            gfx_begin(RGBA(8, 9, 26, 255));
            draw_title(tf);
            gfx_submit();
            g_game.music = MUS_TITLE;                       /* B21: the title music */
#ifdef AUTOTEST
            audio_frame(0, 0, 100, g_game.music);
            if (tf == 40) { autotest_shot("s00_title"); break; }
#else
            SceCtrlData pad;
            sceCtrlPeekBufferPositive(&pad, 1);
            unsigned h = pad.Buttons & 0xFFFF;
            int go = title_go(h & ~tprev);
            int tsfx = SFX_MENU_OK;   /* B21: menu sound on start; the title music runs meanwhile */
            audio_frame(&tsfx, go, 100, g_game.music);
            if (go) break;
            tprev = h;
#endif
        }
#ifndef AUTOTEST
        uint32_t seed = sceKernelGetSystemTimeLow() | 1u;
        city_from_title(&g_game, seed);   /* B23 (CITY_SPEC C1): the city, outside the hideout door */
        LOG_I("title: to the city, seed %08x", (unsigned)seed);
#endif
        prev = 0xFFFF;             /* the press that started is not the first press of the game */
    }
    while (g_running) {
        unsigned held = 0, pressed = 0;
        int lx = 128, ly = 128;
#ifdef AUTOTEST
        if (!autotest_input(&held, &pressed, &lx, &ly)) break;
#else
        SceCtrlData pad;
        sceCtrlPeekBufferPositive(&pad, 1);
        held = pad.Buttons & 0xFFFF;
        pressed = held & ~prev;
        lx = pad.Lx; ly = pad.Ly;
#endif
        prev = held;
        (void)prev;

        unsigned t0 = sceKernelGetSystemTimeLow();
        game_update(&g_game, held, pressed, lx, ly);
#ifndef RELEASE
        time_selftest_poll(&g_game);   /* Z1: a debug-menu request, between two frames */
#endif
        unsigned t1 = sceKernelGetSystemTimeLow();
        if (g_game.mode == GAME_MODE_HUB) draw_hub(&g_game, &st);   /* B21 */
        else { draw_frame(&g_game, &st); draw_hub_overlay(&g_game); }
        unsigned t2 = sceKernelGetSystemTimeLow();
        int ge = gfx_submit();
        g_game.music = music_pick(&g_game);           /* B21 */
        audio_frame(g_game.sfx, g_game.nsfx, g_game.sfx_pitch, g_game.music);
#ifdef AUTOTEST
        autotest_after_draw();
#endif
        st.update_us = (int)(t1 - t0);
        st.draw_us = (int)(t2 - t1);
        st.ge_wait_us = ge;
        unsigned vc = (unsigned)sceDisplayGetVcount();
        fr_frame(&fr_log, vc);
        fr_frame(&fr_hud, vc);
        if (fr_hud.frames >= 60) { st.fps = (fr_fps_x10(&fr_hud) + 5) / 10; fr_reset_window(&fr_hud); }
        log_set_frame(++loop_frame);   /* loop frames: keep counting while the game is paused */
        sumU += t1 - t0; sumD += t2 - t1; sumG += (unsigned)ge;
        if (t1 - t0 > worstU) worstU = t1 - t0;
        if (t2 - t1 > worstD) worstD = t2 - t1;
        if (++frames == 600) {   /* RAM log only; the file is written on sleep and exit */
            int fps = fr_fps_x10(&fr_log);
            /* two lines: one would pass LOG_LINE_MAX and be cut (B4 log) */
            LOG_I("600 frames: %d.%d fps, %u missed vblanks, longest %u vblanks, wave %d%s",
                  fps / 10, fps % 10, fr_log.missed, fr_log.longest, g_game.wave,
                  g_game.paused ? ", paused" : g_game.dbg.open ? ", debug menu" : "");
            LOG_I("  cost: update avg %u us worst %u, draw avg %u us worst %u, GE wait avg %u us, list peak %d KB, dropped %d",
                  sumU / 600, worstU, sumD / 600, worstD, sumG / 600, gfx_list_peak() / 1024, gfx_dropped_batches());
            {
                unsigned load = audio_load_permille();
                LOG_I("  sound: %u effects played, %u dropped (queue full), audio thread %u.%u %% CPU, music %d",
                      audio_played(), audio_dropped(), load / 10, load % 10, g_game.music);
            }
            int nspr, nbind;
            draw_sprites_stats(&nspr, &nbind);
            LOG_I("  sprites: %d drawn, %d texture binds in the last frame", nspr, nbind);
            if (g_game.mode == GAME_MODE_CITY) {   /* B23 (C37): the city's budget in the last frame */
                DrawCityStats cs;
                draw_city_stats(&cs);
                LOG_I("  city: %d tiles, %d boxes, %d sprites, %d binds, %d page changes, %d items", cs.tiles, cs.boxes,
                      cs.sprites, cs.binds, cs.page_changes, cs.items);
            }
            fr_reset_window(&fr_log);
            frames = sumU = sumD = sumG = worstU = worstD = 0;
        }
        if (g_game.stats.minute_done) {   /* playtest: one line per minute */
            int m = g_game.stats.minute_done - 1;
            log_stats_minute(&g_game.stats, m < STATS_MINUTES ? m : STATS_MINUTES - 1);
            g_game.stats.minute_done = 0;
        }
        if (g_game.tester_done) {         /* playtest: the tester's last minute and summary, saved at once */
            log_stats_end(&g_game.stats_prev);
            g_game.tester_done = 0;
            log_save_file();
        }
        if (g_game.run.meta_dirty) {      /* B14: a run ended; B21: or an infiltration, or a purchase in the hideout */
#ifndef AUTOTEST                          /* the picture test never touches the player's save */
            if (meta_save_offer(&g_game.run.meta)) g_game.run.meta_dirty = 0;   /* B24: busy = next frame */
#else
            g_game.run.meta_dirty = 0;
#endif
        }
        meta_save_poll();
        if (save_request_pending(&g_sleepSave)) {
#ifndef AUTOTEST
            meta_save_flush(&g_game.run.meta_dirty, &g_game.run.meta, 200);   /* B24: no write across sleep */
#endif
            LOG_I("going to sleep: log saved");
            log_save_file();
            save_request_ack(&g_sleepSave);
        }
        if (g_game.to_title) { g_game.to_title = 0; break; }   /* B20: the report's X */
    }
#ifdef AUTOTEST
    break;                         /* the script ran once */
#endif
    }
    log_stats_end(&g_game.stats);
#ifndef AUTOTEST
    meta_save_flush(&g_game.run.meta_dirty, &g_game.run.meta, 2000);   /* B24: the last save is out */
#endif
    audio_stop();
    LOG_I("exit");
    log_save_file();
    sceKernelExitGame();
    return 0;
}
