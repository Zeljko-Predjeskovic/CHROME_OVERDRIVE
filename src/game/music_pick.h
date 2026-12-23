/* Which music the game wants now (B21, docs/AUDIO_SPEC.md M9): a pure function of the game
 * state. main.c sets Game.music from it every frame and hands it to the audio side. */
#ifndef GAME_MUSIC_PICK_H
#define GAME_MUSIC_PICK_H
#include "audio/music.h"
#include "combat/ai.h"

/* The boss enemy kind. The boss work package appends AI_BOSS right after AI_SWARM, so its number
 * is AI_SWARM + 1. MERGE HOOK: once AI_BOSS exists, define this as AI_BOSS (or delete the fallback). */
#ifndef MUSIC_BOSS_KIND
#define MUSIC_BOSS_KIND (AI_SWARM + 1)
#endif

struct Game;
int music_pick(const struct Game *g);
#endif
