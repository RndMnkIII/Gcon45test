/* Minijuego de tiro a la diana. */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>

void game_reset(void);                  /* volver a la portada del juego */
void game_tick(void);                   /* un frame (no llamar con destello) */
int  game_trigger(uint32_t seed);       /* 1 = hace falta destello */
void game_shot(int on_screen, int x, int y);   /* resultado del destello */
void game_reload(void);
void game_draw(int calibrated, int gun_present);

#endif
