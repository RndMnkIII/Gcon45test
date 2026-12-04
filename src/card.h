/* Partida guardada del minijuego en una Memory Card. */
#ifndef CARD_H
#define CARD_H

#include <stdint.h>

#define SAVE_RECORDS 10

typedef struct {
    uint32_t score;
    char     name[3];                /* iniciales, sin terminador */
    uint8_t  level;                  /* nivel alcanzado */
} record_t;

typedef struct {
    record_t rec[SAVE_RECORDS];      /* tabla de records, de mayor a menor */
    /* partida para continuar: estado al empezar el nivel */
    uint8_t  cont_valid, cont_level, cont_lives, cont_combo;
    uint32_t cont_score, cont_id;
    uint16_t cont_shots, cont_hits;
} save_t;

enum {
    CARD_OK,
    CARD_NONE,                       /* no hay tarjeta */
    CARD_UNFORMATTED,
    CARD_NO_SAVE,                    /* tarjeta sin nuestra partida */
    CARD_FULL,
    CARD_ERROR,                      /* fallo de comunicacion o escritura */
    CARD_BAD_DIR,                    /* directorio danado: no se escribe */
    CARD_NEWER,                      /* partida de una version posterior */
    CARD_BAD_SAVE                    /* nuestra partida esta danada */
};

/* Buscan en las dos ranuras. 'slot' devuelve 1 o 2. Bloquean mientras duran. */
int card_load(save_t *s, int *slot);
int card_save(const save_t *s, int *slot);

#endif
