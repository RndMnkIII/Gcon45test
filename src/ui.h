/* Utilidades comunes de dibujo, texto e idioma. */
#ifndef UI_H
#define UI_H

#include <stdint.h>
#include "gpu.h"

#define WHITE  RGB(0xF8, 0xF8, 0xF8)
#define BLACK  RGB(0x00, 0x00, 0x00)
#define YELLOW RGB(0xF8, 0xF8, 0x00)
#define RED    RGB(0xF8, 0x30, 0x30)
#define GREEN  RGB(0x20, 0xF8, 0x20)
#define CYAN   RGB(0x00, 0xE0, 0xF8)
#define DIM    RGB(0x48, 0x48, 0x48)

enum { LANG_EN, LANG_ES };
extern int lang;

/* Cada cadena visible lleva las dos versiones juntas. La fuente solo tiene
 * mayusculas sin acentos; '~' pinta la N con virgulilla. */
#define T(en, es) (lang == LANG_ES ? (es) : (en))

/* Formato minimo: %s %c %d %u %X %% con ancho y relleno a ceros */
void print(int x, int y, uint32_t color, const char *f, ...);
void print_center(int y, uint32_t color, const char *f, ...);

void draw_cross(int x, int y, int r, uint32_t color);
void draw_box(int x, int y, int r, uint32_t color);
void draw_disc(int x, int y, int r, uint32_t color);

#endif
