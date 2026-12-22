/* CHROME//OVERDRIVE - PSP entry point.
 *
 * Build 1 has no graphics yet. It boots, checks memory, and measures what the combat core
 * costs on the PSP: a scripted fight with 16 actors for 3600 frames (one minute of play),
 * timed per step. The result is shown on screen and written to log.txt. */
#include <pspkernel.h>
#include <pspctrl.h>
#include <pspdisplay.h>
#include <pspdebug.h>
#include <psppower.h>
#include <string.h>
#include <stdlib.h>
#include "core/log.h"
#include "core/log_file.h"
#include "core/budget.h"
#include "core/sleep_save.h"
#include "combat/combat.h"

#define BUILD_NUMBER 1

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
}

/* the CPU clock really running (ARK can run at another clock than the getters report) */
static int measured_cpu_mhz(void) {
    unsigned t0 = sceKernelGetSystemTimeLow();
    volatile unsigned n = 0;
    for (unsigned i = 0; i < 3000000; i++) n += i;   /* about 3 cycles per iteration at -O2 */
    unsigned us = sceKernelGetSystemTimeLow() - t0;
    return us ? (int)(9000000u / us) : 0;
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

int main(int argc, char **argv) {
    int th = sceKernelCreateThread("cb_thread", cb_thread, 0x11, 0x1000, 0, 0);
    if (th >= 0) sceKernelStartThread(th, 0, 0);
    chdir_to_eboot(argc > 0 ? argv[0] : 0);
    scePowerSetClockFrequency(333, 333, 166);

    log_init(BUILD_NUMBER);
    int mhz = measured_cpu_mhz();
    LOG_I("boot: clock reported %d MHz, timing loop says about %d MHz (rough, calibrate on the PSP)",
          scePowerGetCpuClockFrequency(), mhz);

    pspDebugScreenInit();
    pspDebugScreenSetTextColor(0xFFFFE040);
    pspDebugScreenPrintf("CHROME//OVERDRIVE  build %d\n\n", BUILD_NUMBER);
    pspDebugScreenSetTextColor(0xFFFFFFFF);

    Budget b;
    budget_init(&b);
    budget_need(&b, "heap", HEAP_NEEDED, heap_available());
    budget_need(&b, "outside heap", 1024 * 1024, sceKernelMaxFreeMemSize());
    LOG_I("memory budget %s", budget_ok(&b) ? "ok" : "SHORT");
    for (int i = 0; i < b.n; i++) {
        LOG_I("  %s %s: need %u KB, have %u KB", b.line[i].ok ? "ok" : "SHORT", b.line[i].what,
              (unsigned)(b.line[i].need / 1024), (unsigned)(b.line[i].have / 1024));
        pspDebugScreenPrintf("Memory %-13s %-5s have %6u KB, need %6u KB\n", b.line[i].what,
                             b.line[i].ok ? "ok" : "SHORT", (unsigned)(b.line[i].have / 1024),
                             (unsigned)(b.line[i].need / 1024));
    }
    if (!budget_ok(&b)) pspDebugScreenPrintf("  -> is the 64 MB setting of the CFW on? (PSP-2000 and later)\n");
    pspDebugScreenPrintf("CPU clock: about %d MHz (rough)\n\n", mhz);

    pspDebugScreenPrintf("Combat benchmark: 16 fighters, 3600 frames...\n");
    BenchResult r = combat_benchmark();
    LOG_I("combat bench 16 actors 3600 frames: avg %u.%02u us, worst %u us, hash %08x, alive %d",
          r.avg_us_x100 / 100, r.avg_us_x100 % 100, r.worst_us, (unsigned)r.hash, r.alive);
    pspDebugScreenPrintf("  average per frame: %u.%02u ms\n", r.avg_us_x100 / 100000, (r.avg_us_x100 / 1000) % 100);
    pspDebugScreenPrintf("  worst frame:       %u.%02u ms\n", r.worst_us / 1000, (r.worst_us / 10) % 100);
    pspDebugScreenPrintf("  (budget: 16.67 ms for the whole frame)\n");
    pspDebugScreenPrintf("  state hash %08x, fighters left %d\n\n", (unsigned)r.hash, r.alive);
    pspDebugScreenPrintf("Result saved to log.txt. Press HOME to quit.\n");
    log_save_file();

    while (g_running) {
        if (save_request_pending(&g_sleepSave)) {
            LOG_I("going to sleep: log saved");
            log_save_file();
            save_request_ack(&g_sleepSave);
        }
        sceDisplayWaitVblankStart();
    }
    LOG_I("exit");
    log_save_file();
    sceKernelExitGame();
    return 0;
}
