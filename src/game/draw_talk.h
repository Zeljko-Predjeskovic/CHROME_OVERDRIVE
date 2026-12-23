/* City UI on top of the city picture (CITY_SPEC C16, C18, C19): dialogue box, job card, job board,
 * pause journal. Owner: SYSTEMS (draw_talk.c). draw_city.c (RENDER) calls it last in a city frame. */
#ifndef GAME_DRAW_TALK_H
#define GAME_DRAW_TALK_H
struct Game;
void draw_talk(const struct Game *g);
#endif
