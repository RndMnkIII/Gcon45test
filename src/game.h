/* Minijuego de tiro a la diana (30 niveles). */
#ifndef GAME_H
#define GAME_H

#include <stdint.h>

void game_enter(void);                  /* al entrar en la pantalla JUEGO */
void game_reset(void);                  /* volver al menu del juego */
void game_tick(int gun_present);        /* un frame (no llamar con destello) */
int  game_trigger(uint32_t seed);       /* 1 = hace falta destello */
void game_shot(int on_screen, int x, int y);   /* resultado del destello */
int  game_button_a(void);               /* pausa / atras; 0 = no lo usa */
void game_button_b(void);               /* recargar */
int  game_pad(uint16_t down);           /* mando normal; 1 = usado */
int  game_in_progress(void);            /* no cambiar de pantalla ni de modo */
void game_draw(int calibrated, int gun_present);

#endif
