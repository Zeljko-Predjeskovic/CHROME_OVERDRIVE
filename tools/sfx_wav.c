/* Host tool: renders every effect to build/sfx/<nn>_<name>.wav, to listen on the Mac.
 * make sounds */
#include <stdio.h>
#include <string.h>
#include "audio/synth.h"

static const char *k_name[SFX_COUNT] = { "none", "hit_light", "hit_heavy", "hit_heavy_low", "block", "parry",
    "perfect_parry", "perfect_ring", "dodge", "perfect_dodge", "stagger", "finisher", "finisher_low", "od_on",
    "od_off", "player_hurt", "death", "danger", "wave_clear", "shot", "reload", "laser",
    "hack_up", "hack_done", "hack_abort", "hack_warn",
    "boss_phase", "boss_roar", "alarm", "cam_off", "takedown", "buy", "door", "menu_move", "menu_ok", "horn" };
_Static_assert(SFX_HORN == 35 && SFX_COUNT == 36, "a new effect id needs its name above");
/* what the game plays together for one event */
static const int k_layer[SFX_COUNT] = { [SFX_HIT_HEAVY] = SFX_HIT_HEAVY_LOW, [SFX_PERFECT_PARRY] = SFX_PERFECT_RING,
                                        [SFX_FINISHER] = SFX_FINISHER_LOW };

static void put32(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)(v >> 8 & 255), f); fputc((int)(v >> 16 & 255), f); fputc((int)(v >> 24), f); }
static void put16(FILE *f, unsigned v) { fputc((int)(v & 255), f); fputc((int)(v >> 8 & 255), f); }

int main(void) {
    static Synth s;
    static short buf[2 * SYNTH_RATE * 2];
    for (int id = SFX_NONE + 1; id < SFX_COUNT; id++) {
        if (id == SFX_HIT_HEAVY_LOW || id == SFX_PERFECT_RING || id == SFX_FINISHER_LOW) continue;
        synth_init(&s);
        synth_play(&s, id);
        if (k_layer[id]) synth_play(&s, k_layer[id]);
        int n = (int)(g_sfx[id].dur * SYNTH_RATE) + SYNTH_RATE / 10;
        if (k_layer[id] && (int)(g_sfx[k_layer[id]].dur * SYNTH_RATE) + SYNTH_RATE / 10 > n) n = (int)(g_sfx[k_layer[id]].dur * SYNTH_RATE) + SYNTH_RATE / 10;
        synth_render(&s, buf, n);
        char path[96];
        snprintf(path, sizeof(path), "build/sfx/%02d_%s.wav", id, k_name[id]);
        FILE *f = fopen(path, "wb");
        if (!f) { perror(path); return 1; }
        unsigned bytes = (unsigned)n * 4;
        fwrite("RIFF", 1, 4, f); put32(f, 36 + bytes); fwrite("WAVEfmt ", 1, 8, f);
        put32(f, 16); put16(f, 1); put16(f, 2); put32(f, SYNTH_RATE); put32(f, SYNTH_RATE * 4); put16(f, 4); put16(f, 16);
        fwrite("data", 1, 4, f); put32(f, bytes);
        for (int i = 0; i < 2 * n; i++) put16(f, (unsigned)(unsigned short)buf[i]);
        fclose(f);
        printf("%s\n", path);
    }
    return 0;
}
