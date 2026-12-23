/* Background music (B21). The game logic only says WHICH track should play (Game.music); the
 * audio side (implemented by the audio work package) streams/synthesizes it and crossfades on a change.
 * Shared contract for the parallel B21 work packages: boss sets MUS_BOSS, hub MUS_HUB, etc. */
#ifndef AUDIO_MUSIC_H
#define AUDIO_MUSIC_H
typedef enum {
    MUS_NONE, MUS_TITLE, MUS_HUB, MUS_RUN, MUS_COMBAT, MUS_SHOP, MUS_BOSS, MUS_INFIL, MUS_ALARM,
    MUS_CITY_DAY, MUS_CITY_NIGHT,   /* B23: the open city (CITY_SPEC C36, AUDIO_SPEC M13) */
    MUS_COUNT
} MusicTrack;
#endif
