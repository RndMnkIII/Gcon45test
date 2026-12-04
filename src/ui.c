/* Utilidades comunes de dibujo y texto. */
#include <stdarg.h>
#include "ui.h"

int lang = LANG_EN;

/* GCC puede llamarlas al copiar o iniciar estructuras (no hay libc) */
void *memcpy(void *dst, const void *src, __SIZE_TYPE__ n)
{
    uint8_t *d = dst;
    const uint8_t *s = src;
    while (n--)
        *d++ = *s++;
    return dst;
}

void *memset(void *dst, int c, __SIZE_TYPE__ n)
{
    uint8_t *d = dst;
    while (n--)
        *d++ = (uint8_t)c;
    return dst;
}

static void format(char *out, const char *f, va_list ap)
{
    while (*f) {
        if (*f != '%') {
            *out++ = *f++;
            continue;
        }
        f++;
        char pad = ' ';
        int width = 0;
        if (*f == '0') {
            pad = '0';
            f++;
        }
        while (*f >= '0' && *f <= '9')
            width = width * 10 + (*f++ - '0');

        char tmp[12];
        int n = 0, neg = 0;
        char t = *f++;

        if (t == '%') {
            *out++ = '%';
            continue;
        }
        if (t == 's') {
            const char *s = va_arg(ap, const char *);
            while (*s)
                *out++ = *s++;
            continue;
        }
        if (t == 'c') {
            *out++ = (char)va_arg(ap, int);
            continue;
        }

        uint32_t v = va_arg(ap, uint32_t);
        uint32_t base = (t == 'X') ? 16 : 10;
        if (t == 'd' && (int32_t)v < 0) {
            neg = 1;
            v = 0u - v;
        }
        do {
            tmp[n++] = "0123456789ABCDEF"[v % base];
            v /= base;
        } while (v);
        if (neg)
            tmp[n++] = '-';
        while (width-- > n)
            *out++ = pad;
        while (n)
            *out++ = tmp[--n];
    }
    *out = 0;
}

void print(int x, int y, uint32_t color, const char *f, ...)
{
    char buf[80];
    va_list ap;

    va_start(ap, f);
    format(buf, f, ap);
    va_end(ap);
    gpu_text(x, y, color, buf);
}

void print_center(int y, uint32_t color, const char *f, ...)
{
    char buf[80];
    va_list ap;
    int n = 0;

    va_start(ap, f);
    format(buf, f, ap);
    va_end(ap);
    while (buf[n])
        n++;
    gpu_text((SCREEN_W - n * 8) / 2, y, color, buf);
}

void draw_cross(int x, int y, int r, uint32_t color)
{
    gpu_rect(x - r, y, r - 2, 1, color);
    gpu_rect(x + 3, y, r - 2, 1, color);
    gpu_rect(x, y - r, 1, r - 2, color);
    gpu_rect(x, y + 3, 1, r - 2, color);
    gpu_rect(x, y, 1, 1, color);
}

void draw_box(int x, int y, int r, uint32_t color)
{
    gpu_rect(x - r, y - r, 2 * r + 1, 1, color);
    gpu_rect(x - r, y + r, 2 * r + 1, 1, color);
    gpu_rect(x - r, y - r, 1, 2 * r + 1, color);
    gpu_rect(x + r, y - r, 1, 2 * r + 1, color);
}

/* Circulo relleno a base de lineas horizontales */
void draw_disc(int x, int y, int r, uint32_t color)
{
    int dx = 0;

    for (int dy = -r; dy <= r; dy++) {
        int limit = r * r + r - dy * dy;
        while ((dx + 1) * (dx + 1) <= limit)
            dx++;
        while (dx > 0 && dx * dx > limit)
            dx--;
        gpu_rect(x - dx, y + dy, 2 * dx + 1, 1, color);
    }
}
