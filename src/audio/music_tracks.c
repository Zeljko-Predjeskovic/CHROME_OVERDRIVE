/* The ten songs (B21; B23 adds the two city songs, docs/AUDIO_SPEC.md M10) as pattern data for music_engine.c.
 * Pattern chars: '0'..'9','a'..'e' = scale steps above the chord root (bass, arp) or the key root
 * (lead); '-' hold; '.' rest. Drums: 'x' hit, 'X' accent, 'o' open hat. One string char = one
 * sixteenth; a pattern cycles by its own length (a multiple of 16). Form: one section letter per
 * bar; sec[] says which layers (ML_*) a section plays. */
#include "audio/music_engine.h"

static const int8_t AEOLIAN[7]  = { 0, 2, 3, 5, 7, 8, 10 };
static const int8_t DORIAN[7]   = { 0, 2, 3, 5, 7, 9, 10 };
static const int8_t PHRYGIAN[7] = { 0, 1, 3, 5, 7, 8, 10 };
static const int8_t HARMONIC[7] = { 0, 2, 3, 5, 7, 8, 11 };

#define DRUMS (ML_KICK | ML_SNARE | ML_HATS)

const MusicDef g_music[MUS_COUNT] = {
    [MUS_NONE] = { .name = "none" },

    /* Title: moody, slow, A minor, i-VI-III-VII. Pad and a far arp, half-time drums later. */
    [MUS_TITLE] = {
        .name = "title", .bpm = 84, .root = 45, .scale = AEOLIAN,
        .chords = "1637",
        .form = "AABBCCCCDDDDCCBB", .loop_bar = 2,
        .sec = { ML_PAD, ML_PAD | ML_ARP | ML_BASS, ML_PAD | ML_ARP | ML_BASS | DRUMS,
                 ML_PAD | ML_ARP | ML_BASS | DRUMS | ML_LEAD },
        .bass  = "0-------0---0-4-",
        .arp   = "0.2.4.7.9.7.4.2.",
        .lead  = "4-------2-3-4---" "5-------4---2---" "2-------0-1-2---" "3-------1-------",
        .kick  = "x.........x.....",
        .snare = "........x.......",
        .hats  = "..x...x...x...x.",
        .pad_tones = { 0, 2, 4 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_TRI, .lead_wave = MW_SAW,
        .bass_cut = 0.06f, .bass_env = 0.18f, .bass_dec = 0.9f, .pad_cut = 0.035f, .arp_dec = 0.35f,
        .lead_cut = 0.10f, .vib = 0.006f, .delay_steps = 2, .delay_fb = 0.45f, .delay_mix = 0.45f,
        .lvl_pad = 0.30f, .lvl_bass = 0.42f, .lvl_arp = 0.20f, .lvl_lead = 0.26f, .lvl_kick = 0.48f, .lvl_noise = 0.18f,
    },

    /* Hub: calm lo-fi, D dorian 7th chords, swing, soft sine keys. */
    [MUS_HUB] = {
        .name = "hub", .bpm = 76, .swing_pct = 12, .root = 38, .scale = DORIAN,
        .chords = "1425",
        .form = "ABBBCCCCDDDDCCCC", .loop_bar = 1,
        .sec = { ML_PAD | ML_ARP, ML_PAD | ML_ARP | ML_BASS | ML_HATS, ML_PAD | ML_ARP | ML_BASS | DRUMS,
                 ML_PAD | ML_ARP | ML_BASS | DRUMS | ML_LEAD },
        .bass  = "0-----.-0-4-....",
        .arp   = "..4...2...6...4." "..2...4.....6...",
        .lead  = "....4-2-0-------" "........2-4-5-4-" "....6-5-4-------" "........4-2-1-0-",
        .kick  = "x.....x...x.....",
        .snare = "....x.......x...",
        .hats  = "x.x.x.x.x.x.x.x.",
        .pad_tones = { 0, 2, 6 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_TRI, .arp_wave = MW_SINE, .lead_wave = MW_SINE,
        .bass_cut = 0.08f, .bass_env = 0.08f, .bass_dec = 1.0f, .pad_cut = 0.025f, .arp_dec = 0.6f,
        .lead_cut = 0.2f, .vib = 0.004f, .delay_steps = 2, .delay_fb = 0.35f, .delay_mix = 0.35f,
        .lvl_pad = 0.26f, .lvl_bass = 0.48f, .lvl_arp = 0.30f, .lvl_lead = 0.30f, .lvl_kick = 0.40f, .lvl_noise = 0.10f,
    },

    /* Run: driving synthwave, E minor, octave bass in eighths, four on the floor, brass lead. */
    [MUS_RUN] = {
        .name = "run", .bpm = 112, .root = 40, .scale = AEOLIAN,
        .chords = "1637",
        .form = "AABBCCCCDDDDCCCCDDDDBBCC", .loop_bar = 2,
        .sec = { ML_PAD | ML_ARP, ML_PAD | ML_ARP | ML_BASS | ML_KICK, ML_PAD | ML_ARP | ML_BASS | DRUMS,
                 ML_PAD | ML_ARP | ML_BASS | DRUMS | ML_LEAD },
        .bass  = "0.0.7.0.0.0.7.0.",
        .arp   = "0247024702470247",
        .lead  = "4-----2-4-----7-" "5-------4-2-0---" "2-----4-6-----4-" "6-------5-4-3---",
        .kick  = "x...x...x...x...",
        .snare = "....x.......x...",
        .hats  = "x.o.x.o.x.o.x.o.",
        .pad_tones = { 0, 2, 4 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_SQUARE, .lead_wave = MW_SAW,
        .bass_cut = 0.07f, .bass_env = 0.35f, .bass_dec = 0.18f, .pad_cut = 0.04f, .arp_dec = 0.12f,
        .lead_cut = 0.16f, .vib = 0.005f, .delay_steps = 3, .delay_fb = 0.35f, .delay_mix = 0.30f,
        .lvl_pad = 0.22f, .lvl_bass = 0.45f, .lvl_arp = 0.14f, .lvl_lead = 0.24f, .lvl_kick = 0.52f, .lvl_noise = 0.20f,
    },

    /* Combat: intense darksynth, F# harmonic minor, galloping bass, sixteenth hats, fast arp. */
    [MUS_COMBAT] = {
        .name = "combat", .bpm = 138, .root = 42, .scale = HARMONIC,
        .chords = "1645",
        .form = "AABBCCCCDDDDCCCCDDDDBBCCDDDDCCDD", .loop_bar = 2,
        .sec = { ML_BASS | ML_KICK | ML_HATS, ML_BASS | DRUMS | ML_PAD, ML_BASS | DRUMS | ML_PAD | ML_ARP,
                 ML_BASS | DRUMS | ML_PAD | ML_ARP | ML_LEAD },
        .bass  = "0.000.000.000.07",
        .arp   = "0247424702474247",
        .lead  = "4-4-5-4-2-0-2-4-" "5-5-4-2-0---2---" "3-3-2-0-1-2-3-4-" "6-6-4-1-4---.---",
        .kick  = "x...x...x...x.x.",
        .snare = "....X.......X...",
        .hats  = "xxXxxxXxxxXxxxXx",
        .pad_tones = { 0, 2, 4 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_PULSE, .lead_wave = MW_SAW,
        .bass_cut = 0.08f, .bass_env = 0.45f, .bass_dec = 0.12f, .pad_cut = 0.05f, .arp_dec = 0.08f,
        .lead_cut = 0.22f, .vib = 0.004f, .delay_steps = 3, .delay_fb = 0.30f, .delay_mix = 0.25f,
        .lvl_pad = 0.18f, .lvl_bass = 0.45f, .lvl_arp = 0.13f, .lvl_lead = 0.22f, .lvl_kick = 0.54f, .lvl_noise = 0.20f,
    },

    /* Shop: relaxed, C dorian, syncopated bass, call-and-response lead, light swing. */
    [MUS_SHOP] = {
        .name = "shop", .bpm = 96, .swing_pct = 8, .root = 36, .scale = DORIAN,
        .chords = "14141465",
        .form = "ABBCCCCDDDDCCCCB", .loop_bar = 1,
        .sec = { ML_PAD | ML_ARP, ML_PAD | ML_ARP | ML_BASS | ML_HATS, ML_PAD | ML_ARP | ML_BASS | DRUMS,
                 ML_PAD | ML_ARP | ML_BASS | DRUMS | ML_LEAD },
        .bass  = "0..0..0.7.0..4..",
        .arp   = "..2.4...6.4...2.",
        .lead  = "4-2-0-------...." ".......2-4-5-4-." "6-4-2-------...." "........4-2-1-0-",
        .kick  = "x.....x...x.....",
        .snare = "....x.......x...",
        .hats  = "x.x.x.x.x.x.x.x.",
        .pad_tones = { 0, 2, 6 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SQUARE, .arp_wave = MW_TRI, .lead_wave = MW_SQUARE,
        .bass_cut = 0.06f, .bass_env = 0.20f, .bass_dec = 0.3f, .pad_cut = 0.03f, .arp_dec = 0.25f,
        .lead_cut = 0.12f, .vib = 0.005f, .delay_steps = 3, .delay_fb = 0.30f, .delay_mix = 0.30f,
        .lvl_pad = 0.24f, .lvl_bass = 0.40f, .lvl_arp = 0.22f, .lvl_lead = 0.20f, .lvl_kick = 0.44f, .lvl_noise = 0.12f,
    },

    /* Boss: aggressive, D harmonic minor, pumping octave bass, double kicks, high dramatic lead. */
    [MUS_BOSS] = {
        .name = "boss", .bpm = 150, .root = 38, .scale = HARMONIC,
        .chords = "1165",
        .form = "ABBBCCCCDDDDDDDDCCCCDDDDBBBBDDDD", .loop_bar = 1,
        .sec = { ML_BASS | ML_KICK | ML_HATS, ML_BASS | DRUMS | ML_PAD, ML_BASS | DRUMS | ML_PAD | ML_ARP,
                 ML_BASS | DRUMS | ML_PAD | ML_ARP | ML_LEAD },
        .bass  = "0070007000700074",
        .arp   = "7.4.2.0.7.4.2.0.",
        .lead  = "7-7-.-7-8-7-6-4-" "7-------6---4---" "5-5-.-5-6-5-4-2-" "4-----3-----1---",
        .kick  = "x...x.x.x...x.x.",
        .snare = "....X.......X..x",
        .hats  = "xxxxxxxxxxxxxxxx",
        .pad_tones = { 0, 2, 4 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_SQUARE, .lead_wave = MW_SAW,
        .bass_cut = 0.09f, .bass_env = 0.5f, .bass_dec = 0.10f, .pad_cut = 0.06f, .arp_dec = 0.07f,
        .lead_cut = 0.28f, .vib = 0.008f, .delay_steps = 3, .delay_fb = 0.25f, .delay_mix = 0.22f,
        .lvl_pad = 0.18f, .lvl_bass = 0.46f, .lvl_arp = 0.12f, .lvl_lead = 0.22f, .lvl_kick = 0.54f, .lvl_noise = 0.18f,
    },

    /* Infiltration: tense and sparse, B phrygian, open cold pad, a pulse, a clock tick, far pings. */
    [MUS_INFIL] = {
        .name = "infil", .bpm = 92, .root = 35, .scale = PHRYGIAN,
        .chords = "1121",
        .form = "AABBBBCCCCBBCCBB", .loop_bar = 0,
        .sec = { ML_PAD | ML_HATS, ML_PAD | ML_HATS | ML_BASS | ML_KICK, ML_PAD | ML_HATS | ML_BASS | ML_KICK | ML_ARP },
        .bass  = "0-----..0-0-....",
        .arp   = "........7......." "................" "........9......." "................",
        .lead  = "................",
        .kick  = "x.........x.....",
        .snare = "................",
        .hats  = "..x...x...x...x.",
        .pad_tones = { 0, 4, 8 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_SINE, .lead_wave = MW_SINE,
        .bass_cut = 0.04f, .bass_env = 0.12f, .bass_dec = 0.8f, .pad_cut = 0.02f, .arp_dec = 0.9f,
        .lead_cut = 0.1f, .vib = 0.0f, .delay_steps = 2, .delay_fb = 0.55f, .delay_mix = 0.5f,
        .lvl_pad = 0.34f, .lvl_bass = 0.55f, .lvl_arp = 0.22f, .lvl_lead = 0.0f, .lvl_kick = 0.44f, .lvl_noise = 0.10f,
    },

    /* Alarm: urgent, same B phrygian as the infiltration, semitone siren lead, driving eighths. */
    [MUS_ALARM] = {
        .name = "alarm", .bpm = 132, .root = 35, .scale = PHRYGIAN,
        .chords = "1121",
        .form = "ABBCCCCDDDDCCCCDDDDB", .loop_bar = 1,
        .sec = { ML_BASS | ML_KICK, ML_BASS | DRUMS, ML_BASS | DRUMS | ML_ARP | ML_PAD,
                 ML_BASS | DRUMS | ML_ARP | ML_PAD | ML_LEAD },
        .bass  = "0.0.0.0.0.0.0.1.",
        .arp   = "0404040404040404",
        .lead  = "7-------8-------",
        .kick  = "x...x...x...x...",
        .snare = "....x.......x...",
        .hats  = "xxxxxxxxxxxxxxxx",
        .pad_tones = { 0, 1, 4 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_SQUARE, .lead_wave = MW_SQUARE,
        .bass_cut = 0.08f, .bass_env = 0.4f, .bass_dec = 0.12f, .pad_cut = 0.04f, .arp_dec = 0.06f,
        .lead_cut = 0.2f, .vib = 0.02f, .delay_steps = 3, .delay_fb = 0.2f, .delay_mix = 0.2f,
        .lvl_pad = 0.16f, .lvl_bass = 0.45f, .lvl_arp = 0.12f, .lvl_lead = 0.20f, .lvl_kick = 0.54f, .lvl_noise = 0.18f,
    },

    /* B23 City by day (M13): a laid-back neon groove, F dorian 7th chords, light swing, a
     * syncopated bass, a pulse arp, four-bar call-and-response lead, kick on 1 and the "and" of 2. */
    [MUS_CITY_DAY] = {
        .name = "city_day", .bpm = 102, .swing_pct = 10, .root = 41, .scale = DORIAN,
        .chords = "1474",
        .form = "AABBCCCCDDDDCCCCDDDDBBCC", .loop_bar = 2,
        .sec = { ML_PAD | ML_ARP, ML_PAD | ML_ARP | ML_BASS | ML_HATS, ML_PAD | ML_ARP | ML_BASS | DRUMS,
                 ML_PAD | ML_ARP | ML_BASS | DRUMS | ML_LEAD },
        .bass  = "0..0..7.0..4.2..",
        .arp   = "0.4.7.4.0.4.7.9.",
        .lead  = "4-----2-4-5-4---" "2-----0-------.." "4-----5-7-----5-" "4-2-0-----------",
        .kick  = "x.....x.x.......",
        .snare = "....x.......x...",
        .hats  = "x.xox.x.x.xox.x.",
        .pad_tones = { 0, 2, 6 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_PULSE, .lead_wave = MW_SAW,
        .bass_cut = 0.06f, .bass_env = 0.25f, .bass_dec = 0.25f, .pad_cut = 0.035f, .arp_dec = 0.18f,
        .lead_cut = 0.12f, .vib = 0.006f, .delay_steps = 3, .delay_fb = 0.35f, .delay_mix = 0.30f,
        .lvl_pad = 0.24f, .lvl_bass = 0.44f, .lvl_arp = 0.16f, .lvl_lead = 0.22f, .lvl_kick = 0.46f, .lvl_noise = 0.14f,
    },

    /* B23 City by night (M13): slower and darker on the same tonic, F aeolian. A deep, closed pad
     * carries it, the arp is a few far pings in a long echo, a slow lead, no backbeat. */
    [MUS_CITY_NIGHT] = {
        .name = "city_night", .bpm = 80, .root = 41, .scale = AEOLIAN,
        .chords = "1647",
        .form = "AABBCCCCDDDDCCBB", .loop_bar = 2,
        .sec = { ML_PAD, ML_PAD | ML_ARP | ML_BASS, ML_PAD | ML_ARP | ML_BASS | ML_KICK | ML_HATS,
                 ML_PAD | ML_ARP | ML_BASS | ML_KICK | ML_HATS | ML_LEAD },
        .bass  = "0-----------0-..",
        .arp   = "........7......." "....4..........." "..........9....." "................",
        .lead  = "4---------------" "3-------2-------" "0---------------" "1-------2-------",
        .kick  = "x...........x...",
        .snare = "................",
        .hats  = "....x.......x...",
        .pad_tones = { 0, 2, 4 }, .arp_oct = 2, .lead_oct = 2, .pad_oct = 1,
        .bass_wave = MW_SAW, .arp_wave = MW_SINE, .lead_wave = MW_TRI,
        .bass_cut = 0.04f, .bass_env = 0.10f, .bass_dec = 0.9f, .pad_cut = 0.022f, .arp_dec = 0.8f,
        .lead_cut = 0.08f, .vib = 0.005f, .delay_steps = 3, .delay_fb = 0.50f, .delay_mix = 0.45f,
        .lvl_pad = 0.34f, .lvl_bass = 0.50f, .lvl_arp = 0.22f, .lvl_lead = 0.20f, .lvl_kick = 0.40f, .lvl_noise = 0.08f,
    },
};
