/* GPU por PIO: doble buffer 320x240/256, rectangulos y texto. */
#include "psx.h"
#include "gpu.h"
#include "font.h"

#define FONT_X 640
#define FONT_Y 0
#define CLUT_X 640
#define CLUT_Y 64

int screen_h = 240;
static int back;                     /* buffer oculto: y = back * 256 */

void gpu_wait(void)
{
    while (!(GPU_STAT & (1u << 26))) {}
}

static void upload(int x, int y, int w, int h, const uint16_t *data)
{
    gpu_wait();
    GPU_GP0 = 0x01000000;                        /* vaciar cache */
    GPU_GP0 = 0xA0000000;                        /* CPU -> VRAM */
    GPU_GP0 = (uint32_t)x | ((uint32_t)y << 16);
    GPU_GP0 = (uint32_t)w | ((uint32_t)h << 16);
    for (int i = 0; i < w * h; i += 2)
        GPU_GP0 = (uint32_t)data[i] | ((uint32_t)data[i + 1] << 16);
}

static void load_font(void)
{
    /* 64 glifos (ASCII 32..95), 16 por fila, celdas de 8x8, textura 4 bpp */
    static uint16_t tex[32 * 32];
    static uint16_t clut[16];

    for (int g = 0; g < 64; g++)
        for (int col = 0; col < 5; col++)
            for (int row = 0; row < 7; row++)
                if (font5x7[g][col] & (1 << row)) {
                    int u = (g % 16) * 8 + 1 + col;
                    int v = (g / 16) * 8 + row;
                    tex[v * 32 + u / 4] |= (uint16_t)(1u << ((u % 4) * 4));
                }
    clut[0] = 0x0000;                            /* transparente */
    clut[1] = 0x7FFF;                            /* blanco, se tinta al dibujar */

    upload(FONT_X, FONT_Y, 32, 32, tex);
    upload(CLUT_X, CLUT_Y, 16, 1, clut);
}

void gpu_set_mode(int pal)
{
    screen_h = pal ? 256 : 240;

    int y1 = pal ? (0xA3 - 128) : (0x88 - 120);
    int y2 = y1 + screen_h;

    GPU_GP1 = 0x08000001 | (pal ? 0x08 : 0);     /* 320 px, 15 bpp, progresivo */
    GPU_GP1 = 0x06000000 | 0x260 | ((0x260 + SCREEN_W * 8) << 12);
    GPU_GP1 = 0x07000000 | y1 | (y2 << 10);

    for (int b = 0; b < 2; b++) {
        gpu_wait();
        GPU_GP0 = 0x02000000;
        GPU_GP0 = (uint32_t)(b * 256) << 16;
        GPU_GP0 = SCREEN_W | (256u << 16);
    }
}

void gpu_init(int pal)
{
    GPU_GP1 = 0x00000000;                        /* reset */
    GPU_GP1 = 0x01000000;
    GPU_GP1 = 0x04000000;                        /* DMA desactivado */
    gpu_set_mode(pal);
    GPU_GP1 = 0x05000000;
    gpu_wait();
    GPU_GP0 = 0xE6000000;                        /* sin bit de mascara */
    load_font();
    GPU_GP1 = 0x03000000;                        /* pantalla encendida */
    back = 1;
}

void gpu_vsync(void)
{
    I_STAT = ~1u;                                /* esperar el SIGUIENTE VBlank */
    while (!(I_STAT & 1u)) {}
}

void gpu_flip(void)
{
    GPU_GP1 = 0x05000000 | ((uint32_t)(back * 256) << 10);
    back ^= 1;
}

void gpu_begin(void)
{
    uint32_t y = (uint32_t)back * 256;

    gpu_wait();
    GPU_GP0 = 0xE1000000 | (FONT_X / 64);        /* texpage de la fuente, 4 bpp */
    GPU_GP0 = 0xE2000000;
    GPU_GP0 = 0xE3000000 | (y << 10);
    GPU_GP0 = 0xE4000000 | (SCREEN_W - 1) | ((y + screen_h - 1) << 10);
    GPU_GP0 = 0xE5000000 | (y << 11);
}

void gpu_clear(uint32_t color)
{
    gpu_wait();
    GPU_GP0 = 0x02000000 | color;
    GPU_GP0 = (uint32_t)(back * 256) << 16;
    GPU_GP0 = SCREEN_W | ((uint32_t)screen_h << 16);
}

void gpu_rect(int x, int y, int w, int h, uint32_t color)
{
    if (w <= 0 || h <= 0)
        return;
    gpu_wait();
    GPU_GP0 = 0x60000000 | color;
    GPU_GP0 = (uint16_t)x | ((uint32_t)(uint16_t)y << 16);
    GPU_GP0 = (uint32_t)w | ((uint32_t)h << 16);
}

void gpu_text(int x, int y, uint32_t color, const char *s)
{
    uint32_t tint = (color >> 1) & 0x7F7F7F;     /* 0x80 = factor 1.0 */
    uint32_t clut = ((CLUT_Y << 6) | (CLUT_X >> 4));

    for (; *s; s++, x += 8) {
        int c = (unsigned char)*s;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        if (c == '~')                        /* N con virgulilla */
            c = 94;
        if (c <= 32 || c > 95)
            continue;
        c -= 32;
        gpu_wait();
        GPU_GP0 = 0x64000000 | tint;
        GPU_GP0 = (uint16_t)x | ((uint32_t)(uint16_t)y << 16);
        GPU_GP0 = (uint32_t)((c % 16) * 8) | ((uint32_t)((c / 16) * 8) << 8) | (clut << 16);
        GPU_GP0 = 8 | (8u << 16);
    }
}
