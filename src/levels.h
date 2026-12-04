/* Dificultad de cada uno de los 30 niveles y movimiento de los objetos. */
#ifndef LEVELS_H
#define LEVELS_H

#include <stdint.h>

#define LEVELS       30
#define MAX_OBJECTS  8

/* Movimientos; se estrena uno cada tres niveles */
enum {
    MV_STILL, MV_SLIDE, MV_PINGPONG, MV_ZIGZAG, MV_WAVE,
    MV_CIRCLE, MV_EIGHT, MV_JUMP, MV_SPIRAL, MV_COUNT
};

enum { OB_TARGET, OB_FRIEND, OB_BOMB };

typedef struct {
    int movement;                    /* el que estrena; MV_COUNT = todos */
    int targets;                     /* dianas a la vez */
    int bad;                         /* objetos prohibidos a la vez */
    int goal;                        /* dianas a acertar */
    int seconds;
    int radius;
    int speed;                       /* pixeles por segundo */
    int life_ms;                     /* 0 = las dianas no caducan */
} level_t;

typedef struct {
    int kind, alive, move, r;
    int x, y;                        /* centro en pantalla */
    int32_t fx, fy, vx, vy;          /* posicion y velocidad, 24.8 */
    int cx, cy, ax, ay;              /* centro y amplitudes */
    uint16_t phase, dphase, phase2, dphase2;
    int timer, period;               /* saltos */
    int life;                        /* frames; 0 = no caduca */
    int wait;                        /* frames hasta reaparecer */
} object_t;

typedef struct {
    int xmin, xmax, ymin, ymax;      /* zona de juego (bordes) */
} field_t;

void level_spec(int level, level_t *s);

uint32_t rnd_next(void);
void     rnd_seed(uint32_t seed);
int      rnd(int n);                 /* 0..n-1 */

/* Coloca un objeto nuevo lejos de 'others' y del punto (ax, ay) */
void object_spawn(object_t *o, int kind, const level_t *s, int level, const field_t *f,
                  int fps, const object_t *others, int avoid_x, int avoid_y);
void object_step(object_t *o, const field_t *f, int fps, const object_t *others);

#endif
