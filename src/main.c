/*
 * G-CON45 TEST - herramienta de diagnostico para la pistola Namco G-Con45
 * (GunCon NPC-103) en PlayStation, consolas FPGA y emuladores.
 *
 * Pantallas: DATOS, PUNTERIA, DISPARO, CALIBRACION.
 * Se maneja solo con la pistola:
 *   A             siguiente pantalla (al soltar)
 *   B             accion de la pantalla
 *   A + B         cambiar PAL / NTSC
 *   GATILLO       disparo con destello blanco
 */
#include <stdarg.h>
#include "psx.h"
#include "gpu.h"
#include "joy.h"

#define VERSION "1.0"

/* Bits de botones (halfword activo a nivel bajo, aqui ya invertido) */
#define GUN_A        (1u << 3)
#define GUN_TRIGGER  (1u << 13)
#define GUN_B        (1u << 14)

#define PAD_SELECT   (1u << 0)
#define PAD_L1       (1u << 10)
#define PAD_R1       (1u << 11)
#define PAD_TRIANGLE (1u << 12)
#define PAD_CROSS    (1u << 14)

#define ID_GUNCON    0x63

#define WHITE  RGB(0xF8, 0xF8, 0xF8)
#define BLACK  RGB(0x00, 0x00, 0x00)
#define YELLOW RGB(0xF8, 0xF8, 0x00)
#define RED    RGB(0xF8, 0x30, 0x30)
#define GREEN  RGB(0x20, 0xF8, 0x20)
#define CYAN   RGB(0x00, 0xE0, 0xF8)
#define DIM    RGB(0x48, 0x48, 0x48)

enum { SCR_DATA, SCR_AIM, SCR_SHOOT, SCR_CAL, SCR_COUNT };
enum { G_ABSENT, G_OK, G_NOLIGHT, G_UNEXPECTED, G_OTHER };

static const char *const screen_name[SCR_COUNT] = {
    "DATOS", "PUNTERIA", "DISPARO", "CALIBRACION"
};

static const char *const status_name[] = {
    "SIN PISTOLA", "OK", "SIN LUZ", "LUZ INESPERADA", "CODIGO RARO"
};

typedef struct {
    int      status;
    uint16_t x, y;
    uint16_t buttons;                /* 1 = pulsado */
} gun_t;

/* Calibracion lineal por dos puntos: crudo (xa,ya)-(xb,yb) -> pantalla */
typedef struct {
    int xa, xb, ya, yb;
    int sxa, sxb, sya, syb;
    int user;
} cal_t;

/* Fondos para probar el umbral de brillo de la pistola */
static const struct { const char *name; uint32_t color; int light; } bg_list[] = {
    { "NEGRO",     RGB(0x00, 0x00, 0x00), 0 },
    { "GRIS 40H",  RGB(0x40, 0x40, 0x40), 0 },
    { "GRIS 68H",  RGB(0x68, 0x68, 0x68), 0 },
    { "GRIS 80H",  RGB(0x80, 0x80, 0x80), 0 },
    { "GRIS C0H",  RGB(0xC0, 0xC0, 0xC0), 1 },
    { "BLANCO",    RGB(0xF8, 0xF8, 0xF8), 1 },
    { "AZUL 78H",  RGB(0x00, 0x00, 0x78), 0 },
    { "VERDE 78H", RGB(0x00, 0x78, 0x00), 0 },
    { "ROJO 98H",  RGB(0x98, 0x00, 0x00), 0 },
};
#define BG_COUNT ((int)(sizeof bg_list / sizeof bg_list[0]))

/* ------------------------------------------------------------------ */

static joy_t joy[2];
static gun_t gun;
static int   gun_port;
static int   video_pal;
static int   screen;
static cal_t cal[2];

static int bg_data = 2;              /* GRIS 68H */
static int bg_aim  = 4;              /* GRIS C0H */

static struct {
    uint32_t frames, ok, nolight, unexpected, other, bus;
    uint32_t nolight_run;
} cnt;

#define HIST 64
static uint16_t hist_x[HIST], hist_y[HIST];
static int hist_n, hist_pos;

#define TRAIL 24
static int16_t trail_x[TRAIL], trail_y[TRAIL];
static int trail_n, trail_pos;

/* Destello */
#define FLASH_WHITE_LAST 2           /* edades 0..2 dibujan blanco */
#define FLASH_READ_FIRST 2           /* primera lectura sobre blanco */
#define FLASH_READ_LAST  5
static int flash_age = -1;
static int flash_first_light;

static struct {
    int valid, hit;
    uint16_t x, y;
    int sx, sy, light_frame;
} last_shot;

#define MARKS 16
static struct { int16_t x, y; } marks[MARKS];
static int mark_n, mark_pos;
static uint32_t shots, misses;

static int cal_step;                 /* 0, 1 = puntos; 2 = comprobacion */
static int cal_raw_x[2], cal_raw_y[2];
static const char *cal_msg = "";
static int cal_check_valid, cal_err_x, cal_err_y;

/* ------------------------------------------------------------------ */
/* Formateo minimo: %s %c %d %u %X con ancho y relleno a ceros */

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

static void print(int x, int y, uint32_t color, const char *f, ...)
{
    char buf[80];
    va_list ap;

    va_start(ap, f);
    format(buf, f, ap);
    va_end(ap);
    gpu_text(x, y, color, buf);
}

static void print_center(int y, uint32_t color, const char *s)
{
    int n = 0;
    while (s[n])
        n++;
    gpu_text((SCREEN_W - n * 8) / 2, y, color, s);
}

/* ------------------------------------------------------------------ */

static void cal_default(int pal)
{
    cal_t *c = &cal[pal];

    /* X cuenta a 8 MHz desde HSYNC (centrado en el rango 4Dh..1CDh que da
     * psx-spx); Y son lineas desde VSYNC. Cada pistola/TV se desvia algo:
     * para eso esta la pantalla de calibracion. */
    c->sxa = 0;
    c->sxb = SCREEN_W;
    c->xa  = pal ? 77 : 79;
    c->xb  = c->xa + (pal ? 385 : 381);
    c->sya = 0;
    c->syb = pal ? 256 : 240;
    c->ya  = pal ? 35 : 16;
    c->yb  = c->ya + c->syb;
    c->user = 0;
}

static void map_point(int rx, int ry, int *sx, int *sy)
{
    const cal_t *c = &cal[video_pal];

    *sx = c->sxa + (rx - c->xa) * (c->sxb - c->sxa) / (c->xb - c->xa);
    *sy = c->sya + (ry - c->ya) * (c->syb - c->sya) / (c->yb - c->ya);
}

static void target_pos(int i, int *x, int *y)
{
    static const int8_t fx[5] = { 0, -1, 1, -1, 1 };
    static const int8_t fy[5] = { 0, -1, -1, 1, 1 };

    *x = SCREEN_W / 2 + fx[i] * 120;
    *y = screen_h / 2 + fy[i] * 72;
}

static void reset_stats(void)
{
    cnt.frames = cnt.ok = cnt.nolight = cnt.unexpected = 0;
    cnt.other = cnt.bus = cnt.nolight_run = 0;
    hist_n = hist_pos = 0;
}

static void set_screen(int s)
{
    screen = s;
    flash_age = -1;
    trail_n = trail_pos = 0;
    cal_step = 0;
    cal_msg = "";
    cal_check_valid = 0;
}

static void toggle_video(void)
{
    video_pal ^= 1;
    gpu_set_mode(video_pal);
    mark_n = mark_pos = 0;
    last_shot.valid = 0;
    reset_stats();
    set_screen(screen);
}

/* ------------------------------------------------------------------ */

static gun_t parse_gun(const joy_t *j)
{
    gun_t g = { G_ABSENT, 0, 0, 0 };

    if (j->len < 9 || j->rx[1] != ID_GUNCON || j->rx[2] != 0x5A)
        return g;
    g.buttons = (uint16_t)~(j->rx[3] | (j->rx[4] << 8));
    g.x = (uint16_t)(j->rx[5] | (j->rx[6] << 8));
    g.y = (uint16_t)(j->rx[7] | (j->rx[8] << 8));
    if (g.x != 1)
        g.status = G_OK;
    else if (g.y == 0x0A)
        g.status = G_NOLIGHT;
    else if (g.y == 0x05)
        g.status = G_UNEXPECTED;
    else
        g.status = G_OTHER;
    return g;
}

static void poll_ports(void)
{
    static int had_gun;

    /* La pistola se lee primero, justo al empezar el VBlank */
    joy_poll(gun_port, &joy[gun_port]);
    joy_poll(gun_port ^ 1, &joy[gun_port ^ 1]);

    gun = parse_gun(&joy[gun_port]);
    if (gun.status == G_ABSENT) {
        if (had_gun)
            cnt.bus++;
        gun_t other = parse_gun(&joy[gun_port ^ 1]);
        if (other.status != G_ABSENT) {
            gun_port ^= 1;
            gun = other;
        }
    }
    had_gun = gun.status != G_ABSENT;

    cnt.frames++;
    switch (gun.status) {
    case G_OK:
        cnt.ok++;
        cnt.nolight_run = 0;
        hist_x[hist_pos] = gun.x;
        hist_y[hist_pos] = gun.y;
        hist_pos = (hist_pos + 1) % HIST;
        if (hist_n < HIST)
            hist_n++;
        break;
    case G_NOLIGHT:    cnt.nolight++; cnt.nolight_run++; break;
    case G_UNEXPECTED: cnt.unexpected++; break;
    case G_OTHER:      cnt.other++; break;
    default: break;
    }
}

static void add_mark(int x, int y)
{
    marks[mark_pos].x = (int16_t)x;
    marks[mark_pos].y = (int16_t)y;
    mark_pos = (mark_pos + 1) % MARKS;
    if (mark_n < MARKS)
        mark_n++;
}

static void calibration_shot(void)
{
    cal_t *c = &cal[video_pal];

    if (cal_step < 2) {
        if (!last_shot.hit) {
            cal_msg = "SIN LECTURA, REPITE";
            return;
        }
        cal_raw_x[cal_step] = last_shot.x;
        cal_raw_y[cal_step] = last_shot.y;
        cal_msg = "";
        if (++cal_step == 2) {
            if (cal_raw_x[1] - cal_raw_x[0] < 50 || cal_raw_y[1] - cal_raw_y[0] < 50) {
                cal_msg = "PUNTOS INCOHERENTES, REPITE";
                cal_step = 0;
                return;
            }
            c->xa = cal_raw_x[0];
            c->ya = cal_raw_y[0];
            c->xb = cal_raw_x[1];
            c->yb = cal_raw_y[1];
            c->sxa = 32;
            c->sya = 32;
            c->sxb = SCREEN_W - 32;
            c->syb = screen_h - 32;
            c->user = 1;
            cal_check_valid = 0;
        }
    } else if (last_shot.hit) {
        cal_check_valid = 1;
        cal_err_x = last_shot.sx - SCREEN_W / 2;
        cal_err_y = last_shot.sy - screen_h / 2;
    }
}

static void shot_done(int hit)
{
    last_shot.valid = 1;
    last_shot.hit = hit;
    last_shot.light_frame = flash_first_light;
    if (hit) {
        last_shot.x = gun.x;
        last_shot.y = gun.y;
        map_point(gun.x, gun.y, &last_shot.sx, &last_shot.sy);
    }
    shots++;
    if (!hit)
        misses++;

    if (screen == SCR_SHOOT && hit)
        add_mark(last_shot.sx, last_shot.sy);
    if (screen == SCR_CAL)
        calibration_shot();
}

/* Se llama una vez por frame, despues de leer la pistola */
static void flash_update(void)
{
    if (flash_age < 0)
        return;
    flash_age++;
    if (gun.status == G_OK && !flash_first_light)
        flash_first_light = flash_age;
    if (flash_age >= FLASH_READ_FIRST && gun.status == G_OK) {
        shot_done(1);
        flash_age = -1;
    } else if (flash_age >= FLASH_READ_LAST) {
        shot_done(0);
        flash_age = -1;
    }
}

static void screen_action(void)
{
    switch (screen) {
    case SCR_DATA:
        bg_data = (bg_data + 1) % BG_COUNT;
        break;
    case SCR_AIM:
        bg_aim = (bg_aim + 1) % BG_COUNT;
        break;
    case SCR_SHOOT:
        mark_n = mark_pos = 0;
        shots = misses = 0;
        last_shot.valid = 0;
        break;
    case SCR_CAL:
        cal_default(video_pal);
        set_screen(SCR_CAL);
        cal_msg = "VALORES POR DEFECTO";
        break;
    }
}

static void input_gun(void)
{
    static uint16_t prev;
    static int combo, armed_a;

    if (gun.status == G_ABSENT) {
        prev = 0;
        armed_a = 0;
        return;
    }

    uint16_t now  = gun.buttons;
    uint16_t down = now & ~prev;
    uint16_t up   = prev & ~now;
    prev = now;

    if (down & GUN_A) {
        combo = 0;
        armed_a = 1;
    }
    if ((now & GUN_A) && (down & GUN_B)) {
        combo = 1;
        toggle_video();
    } else if (down & GUN_B) {
        screen_action();
    }
    if ((up & GUN_A) && armed_a) {
        armed_a = 0;
        if (!combo)
            set_screen((screen + 1) % SCR_COUNT);
    }

    if (down & GUN_TRIGGER) {
        if (screen == SCR_AIM) {
            trail_n = trail_pos = 0;
        } else if (flash_age < 0) {
            flash_age = 0;
            flash_first_light = 0;
        }
    }
}

/* Mando normal (opcional) en cualquiera de los dos puertos */
static void input_pad(void)
{
    static uint16_t prev[2] = { 0xFFFF, 0xFFFF };
    uint16_t down = 0;

    for (int p = 0; p < 2; p++) {
        const joy_t *j = &joy[p];
        int type = j->rx[1] >> 4;

        if (j->len < 5 || j->rx[2] != 0x5A || (type != 4 && type != 5 && type != 7)) {
            prev[p] = 0xFFFF;
            continue;
        }
        uint16_t now = (uint16_t)~(j->rx[3] | (j->rx[4] << 8));
        down |= now & ~prev[p];
        prev[p] = now;
    }

    if (down & PAD_R1)       set_screen((screen + 1) % SCR_COUNT);
    if (down & PAD_L1)       set_screen((screen + SCR_COUNT - 1) % SCR_COUNT);
    if (down & PAD_CROSS)    screen_action();
    if (down & PAD_SELECT)   toggle_video();
    if (down & PAD_TRIANGLE) reset_stats();
}

/* ------------------------------------------------------------------ */
/* Dibujo */

static void draw_cross(int x, int y, int r, uint32_t color)
{
    gpu_rect(x - r, y, r - 2, 1, color);
    gpu_rect(x + 3, y, r - 2, 1, color);
    gpu_rect(x, y - r, 1, r - 2, color);
    gpu_rect(x, y + 3, 1, r - 2, color);
    gpu_rect(x, y, 1, 1, color);
}

static void draw_box(int x, int y, int r, uint32_t color)
{
    gpu_rect(x - r, y - r, 2 * r + 1, 1, color);
    gpu_rect(x - r, y + r, 2 * r + 1, 1, color);
    gpu_rect(x - r, y - r, 1, 2 * r + 1, color);
    gpu_rect(x + r, y - r, 1, 2 * r + 1, color);
}

static void draw_header(uint32_t fg)
{
    print(16, 12, fg, "GCON45 " VERSION);
    print(112, 12, fg, "%s", screen_name[screen]);
    print(240, 12, fg, "%s %u", video_pal ? "PAL" : "NTSC", (uint32_t)screen_h);
}

static const char *device_name(const joy_t *j)
{
    if (j->len < 2 || j->rx[1] == 0xFF)
        return "SIN RESPUESTA";
    switch (j->rx[1]) {
    case 0x63: return "G-CON45";
    case 0x41: return "MANDO DIGITAL";
    case 0x73: return "MANDO ANALOGICO";
    case 0x53: return "STICK ANALOGICO";
    case 0x31: return "JUSTIFIER (NO VALE)";
    case 0x23: return "NEGCON";
    case 0x12: return "RATON";
    case 0x80: return "MULTITAP";
    default:   return "DESCONOCIDO";
    }
}

static void draw_button(int x, int y, const char *name, int on, uint32_t fg)
{
    gpu_rect(x, y - 1, 9, 9, fg);
    gpu_rect(x + 1, y, 7, 7, on ? GREEN : BLACK);
    gpu_text(x + 14, y, fg, name);
}

static void draw_data(void)
{
    uint32_t fg = bg_list[bg_data].light ? BLACK : WHITE;

    gpu_clear(bg_list[bg_data].color);
    draw_header(fg);

    for (int p = 0; p < 2; p++) {
        const joy_t *j = &joy[p];
        if (j->len >= 3)
            print(16, 28 + p * 10, fg, "PUERTO %d: ID %02X%02X %s",
                  p + 1, j->rx[2], j->rx[1], device_name(j));
        else
            print(16, 28 + p * 10, fg, "PUERTO %d: %s", p + 1, device_name(j));
    }

    const joy_t *j = &joy[gun_port];
    int x = 16;
    gpu_text(x, 52, fg, "RAW");
    x += 32;
    for (int i = 0; i < j->len; i++, x += 24)
        print(x, 52, fg, "%02X", j->rx[i]);
    print(16, 62, fg, "BYTES %d  ACK %d  ACK MAX %u US",
          j->len, j->acks, j->ack_max_us);

    draw_button(16, 76, "GATILLO", gun.buttons & GUN_TRIGGER, fg);
    draw_button(112, 76, "A", gun.buttons & GUN_A, fg);
    draw_button(160, 76, "B", gun.buttons & GUN_B, fg);

    print(16, 90, fg, "X %04X (%3u)   Y %04X (%3u)", gun.x, gun.x, gun.y, gun.y);
    print(16, 100, fg, "ESTADO: %s", status_name[gun.status]);
    if (gun.status == G_OK) {
        int sx, sy;
        map_point(gun.x, gun.y, &sx, &sy);
        print(16, 110, fg, "PANTALLA %d,%d  %s", sx, sy,
              cal[video_pal].user ? "CALIBRADO" : "SIN CALIBRAR");
    }

    if (hist_n) {
        uint16_t xmin = 0xFFFF, xmax = 0, ymin = 0xFFFF, ymax = 0;
        for (int i = 0; i < hist_n; i++) {
            if (hist_x[i] < xmin) xmin = hist_x[i];
            if (hist_x[i] > xmax) xmax = hist_x[i];
            if (hist_y[i] < ymin) ymin = hist_y[i];
            if (hist_y[i] > ymax) ymax = hist_y[i];
        }
        print(16, 124, fg, "ULTIMAS %d LECTURAS VALIDAS:", hist_n);
        print(16, 134, fg, "X MIN %3u MAX %3u DISPERSION %u", xmin, xmax, xmax - xmin);
        print(16, 144, fg, "Y MIN %3u MAX %3u DISPERSION %u", ymin, ymax, ymax - ymin);
    }

    print(16, 158, fg, "OK %u  SIN LUZ %u", cnt.ok, cnt.nolight);
    print(16, 168, fg, "LUZ INESP %u  RARO %u  ERR BUS %u",
          cnt.unexpected, cnt.other, cnt.bus);

    if (last_shot.valid) {
        if (last_shot.hit)
            print(16, 182, fg, "DISPARO: X %3u Y %3u", last_shot.x, last_shot.y);
        else
            print(16, 182, fg, "DISPARO: SIN LECTURA");
    }

    if (gun.status == G_ABSENT)
        gpu_text(16, 194, fg, "CONECTA LA PISTOLA (PUERTO 1 O 2)");
    else if (cnt.nolight_run > 300 && bg_list[bg_data].color != BLACK)
        gpu_text(16, 194, fg, "SIEMPRE SIN LUZ: REVISA VIDEO/CSYNC");

    print(16, screen_h - 30, fg, "A:PANTALLA B:FONDO %s", bg_list[bg_data].name);
    gpu_text(16, screen_h - 20, fg, "A+B:PAL/NTSC  GATILLO:DESTELLO");

    if (gun.status == G_OK) {
        int sx, sy;
        map_point(gun.x, gun.y, &sx, &sy);
        draw_cross(sx, sy, 10, YELLOW);
    }
}

static void draw_aim(void)
{
    uint32_t bg = bg_list[bg_aim].color;
    uint32_t fg = bg_list[bg_aim].light ? BLACK : WHITE;

    gpu_clear(bg);

    /* marco y centro: sirven para ver recorte y desplazamiento */
    gpu_rect(0, 0, SCREEN_W, 1, fg);
    gpu_rect(0, screen_h - 1, SCREEN_W, 1, fg);
    gpu_rect(0, 0, 1, screen_h, fg);
    gpu_rect(SCREEN_W - 1, 0, 1, screen_h, fg);
    for (int i = 0; i < 5; i++) {
        int x, y;
        target_pos(i, &x, &y);
        draw_box(x, y, 6, fg);
        gpu_rect(x, y, 1, 1, fg);
    }
    draw_header(fg);

    if (gun.status == G_OK) {
        int sx, sy;
        map_point(gun.x, gun.y, &sx, &sy);
        trail_x[trail_pos] = (int16_t)sx;
        trail_y[trail_pos] = (int16_t)sy;
        trail_pos = (trail_pos + 1) % TRAIL;
        if (trail_n < TRAIL)
            trail_n++;
    }
    for (int i = 0; i < trail_n; i++)
        gpu_rect(trail_x[i] - 1, trail_y[i] - 1, 2, 2, RED);

    if (gun.status == G_OK) {
        int sx, sy;
        map_point(gun.x, gun.y, &sx, &sy);
        gpu_rect(0, sy, SCREEN_W, 1, RED);
        gpu_rect(sx, 0, 1, screen_h, RED);
        draw_box(sx, sy, 5, RED);
        print(16, screen_h - 40, fg, "X %3u Y %3u -> %d,%d", gun.x, gun.y, sx, sy);
    } else {
        print(16, screen_h - 40, fg, "%s", status_name[gun.status]);
    }
    print(16, screen_h - 30, fg, "B:FONDO %s", bg_list[bg_aim].name);
    gpu_text(16, screen_h - 20, fg, "GATILLO:BORRAR RASTRO  A:PANTALLA");
}

static void draw_shoot(void)
{
    gpu_clear(BLACK);
    draw_header(DIM);

    for (int i = 0; i < 5; i++) {
        int x, y;
        target_pos(i, &x, &y);
        draw_box(x, y, 10, DIM);
        draw_box(x, y, 4, DIM);
        gpu_rect(x, y, 1, 1, DIM);
    }
    for (int i = 0; i < mark_n; i++) {
        int newest = (mark_pos + MARKS - 1) % MARKS;
        draw_cross(marks[i].x, marks[i].y, 6, i == newest ? YELLOW : RED);
    }

    print(16, 28, CYAN, "DISPAROS %u  FALLOS %u", shots, misses);
    if (last_shot.valid && last_shot.hit) {
        int best = 0, best_d = 0x7FFFFFFF, bx = 0, by = 0;
        for (int i = 0; i < 5; i++) {
            int x, y;
            target_pos(i, &x, &y);
            int dx = last_shot.sx - x, dy = last_shot.sy - y;
            int d = dx * dx + dy * dy;
            if (d < best_d) {
                best_d = d;
                best = i;
                bx = dx;
                by = dy;
            }
        }
        print(16, screen_h - 50, CYAN, "CRUDO X %3u Y %3u", last_shot.x, last_shot.y);
        print(16, screen_h - 40, CYAN, "PANT %d,%d  DIANA %d ERR %d,%d",
              last_shot.sx, last_shot.sy, best + 1, bx, by);
        print(16, screen_h - 30, CYAN, "LUZ EN FRAME +%d (NORMAL +2)", last_shot.light_frame);
    } else if (last_shot.valid) {
        gpu_text(16, screen_h - 40, RED, "SIN LECTURA TRAS EL DESTELLO");
    }
    gpu_text(16, screen_h - 20, DIM, "B:BORRAR  A:PANTALLA");
}

static void draw_calibration(void)
{
    gpu_clear(BLACK);
    draw_header(DIM);

    if (cal_step < 2) {
        int x = cal_step ? SCREEN_W - 32 : 32;
        int y = cal_step ? screen_h - 32 : 32;
        draw_cross(x, y, 12, WHITE);
        draw_box(x, y, 6, WHITE);
        print_center(screen_h / 2 - 12, WHITE, "DISPARA AL CENTRO DE LA CRUZ");
        print_center(screen_h / 2 + 2, WHITE, cal_step ? "PUNTO 2 DE 2" : "PUNTO 1 DE 2");
    } else {
        draw_cross(SCREEN_W / 2, screen_h / 2, 12, WHITE);
        print_center(48, GREEN, "CALIBRADO. DISPARA AL CENTRO");
        print_center(60, GREEN, "PARA COMPROBAR");
        if (cal_check_valid) {
            print(96, screen_h / 2 + 24, CYAN, "ERROR %d,%d PX", cal_err_x, cal_err_y);
            draw_cross(SCREEN_W / 2 + cal_err_x, screen_h / 2 + cal_err_y, 6, YELLOW);
        }
        const cal_t *c = &cal[video_pal];
        print(48, screen_h - 56, DIM, "X %3d-%3d  Y %3d-%3d", c->xa, c->xb, c->ya, c->yb);
    }
    print_center(screen_h - 40, YELLOW, cal_msg);
    gpu_text(16, screen_h - 20, DIM, "B:POR DEFECTO  A:PANTALLA");
}

/* ------------------------------------------------------------------ */

static void spu_mute(void)
{
    /* La BIOS puede dejar sonando el arranque */
    SPU_MVOL_L = 0;
    SPU_MVOL_R = 0;
    SPU_KOFF_LO = 0xFFFF;
    SPU_KOFF_HI = 0x00FF;
    SPU_CNT = 0;
}

int main(void)
{
    I_MASK = 0;
    TIM2_MODE = 0x0200;              /* reloj / 8, cuenta libre */
    spu_mute();

    video_pal = BIOS_REGION == 'E';
    cal_default(0);
    cal_default(1);
    gpu_init(video_pal);
    joy_init();

    for (;;) {
        gpu_vsync();
        gpu_flip();                  /* se muestra lo dibujado el frame anterior */

        poll_ports();
        flash_update();
        input_gun();
        input_pad();

        gpu_begin();
        if (flash_age >= 0 && flash_age <= FLASH_WHITE_LAST) {
            gpu_clear(WHITE);
        } else {
            switch (screen) {
            case SCR_DATA:  draw_data();        break;
            case SCR_AIM:   draw_aim();         break;
            case SCR_SHOOT: draw_shoot();       break;
            default:        draw_calibration(); break;
            }
        }
        gpu_wait();
    }
}
