#ifndef GPU_H
#define GPU_H

#include <stdint.h>

#define RGB(r, g, b) ((uint32_t)(r) | ((uint32_t)(g) << 8) | ((uint32_t)(b) << 16))

#define SCREEN_W 320

extern int screen_h;                 /* 240 (NTSC) o 256 (PAL) */

void gpu_init(int pal);
void gpu_set_mode(int pal);
void gpu_vsync(void);
void gpu_flip(void);                 /* mostrar lo dibujado y cambiar de buffer */
void gpu_begin(void);                /* preparar el buffer oculto */
void gpu_wait(void);
void gpu_clear(uint32_t color);
void gpu_rect(int x, int y, int w, int h, uint32_t color);
void gpu_text(int x, int y, uint32_t color, const char *s);

#endif
