/*
 * Tiro a la diana: 20 dianas, cargador de 6 balas, se recarga disparando
 * fuera de la pantalla (o con B). Las ultimas dianas se mueven y duran menos.
 */
#include "ui.h"
#include "snd.h"
#include "game.h"

#define TARGETS 20
#define AMMO    6

#define R_OUT   18
#define R_MID   12
#define R_IN    6

/* Zona en la que aparecen las dianas. En NTSC no se baja de la linea 203:
 * en algun montaje la pistola no llega a leer la parte inferior. */
#define X_MIN   36
#define X_MAX   (SCREEN_W - 36)
#define Y_MIN   62

#define SKY     RGB(0x10, 0x20, 0x48)
#define GROUND  RGB(0x18, 0x38, 0x18)

enum { GS_TITLE, GS_PLAY, GS_OVER };

static struct {
    int state;
    int score, best, new_best;
    int num, hits, shots, ammo;
    int reload_t, wait_t, over_t;
    int alive, x16, y, vx16, life, life_max;
    int live_round;                  /* el destello pendiente gasto bala */
    int mark_t, mark_x, mark_y, mark_points;
    int msg_t;
    const char *msg;
    uint32_t rng, blink;
} g;

static int fps(void)   { return screen_h == 256 ? 50 : 60; }
static int y_max(void) { return screen_h == 256 ? 205 : 185; }

static int rnd(int n)
{
    g.rng ^= g.rng << 13;
    g.rng ^= g.rng >> 17;
    g.rng ^= g.rng << 5;
    return (int)(g.rng % (uint32_t)n);
}

static void message(const char *s)
{
    g.msg = s;
    g.msg_t = fps() * 3 / 5;
}

void game_reset(void)
{
    g.state = GS_TITLE;
    g.mark_t = g.msg_t = 0;
    g.live_round = 0;
}

static void start(uint32_t seed)
{
    g.rng ^= seed * 2654435761u;
    if (!g.rng)
        g.rng = 0x1234567;
    g.state = GS_PLAY;
    g.score = g.num = g.hits = g.shots = 0;
    g.ammo = AMMO;
    g.alive = 0;
    g.reload_t = g.mark_t = g.live_round = 0;
    g.wait_t = fps();
    message(T("READY!", "PREPARADO!"));
    snd_play(SFX_START);
}

static void finish(void)
{
    g.state = GS_OVER;
    g.over_t = 0;
    g.new_best = g.score > g.best;
    if (g.new_best)
        g.best = g.score;
    snd_play(SFX_OVER);
}

static void spawn(void)
{
    int prev_x = g.x16 / 16, prev_y = g.y;
    int x, y, tries = 0;

    do {
        x = X_MIN + rnd(X_MAX - X_MIN + 1);
        y = Y_MIN + rnd(y_max() - Y_MIN + 1);
    } while (++tries < 8 &&
             (x - prev_x) * (x - prev_x) + (y - prev_y) * (y - prev_y) < 80 * 80);

    g.num++;
    g.alive = 1;
    g.x16 = x * 16;
    g.y = y;
    /* de 2,5 s la primera a 1,2 s la ultima */
    g.life_max = g.life = fps() * (250 - (g.num - 1) * 130 / (TARGETS - 1)) / 100;
    g.vx16 = 0;
    if (g.num > 8) {
        int speed = (g.num > 14 ? 90 : 50) * 16 / fps();    /* pixeles/s */
        g.vx16 = rnd(2) ? speed : -speed;
    }
}

void game_tick(void)
{
    g.blink++;
    if (g.mark_t)
        g.mark_t--;
    if (g.msg_t)
        g.msg_t--;
    if (g.state == GS_OVER)
        g.over_t++;
    if (g.state != GS_PLAY)
        return;

    if (g.reload_t && --g.reload_t == 0)
        g.ammo = AMMO;

    if (g.alive) {
        g.x16 += g.vx16;
        if (g.x16 < X_MIN * 16 || g.x16 > X_MAX * 16) {
            g.vx16 = -g.vx16;
            g.x16 += 2 * g.vx16;
        }
        if (--g.life <= 0) {
            g.alive = 0;
            g.wait_t = fps() / 2;
            message(T("TOO SLOW", "DEMASIADO LENTO"));
        }
    } else if (g.wait_t) {
        g.wait_t--;
    } else if (g.num == TARGETS) {
        finish();
    } else {
        spawn();
    }
}

void game_reload(void)
{
    if (g.state != GS_PLAY || g.reload_t || g.ammo == AMMO)
        return;
    g.reload_t = fps() * 2 / 5;
    snd_play(SFX_RELOAD);
}

int game_trigger(uint32_t seed)
{
    if (g.state == GS_TITLE || (g.state == GS_OVER && g.over_t > fps())) {
        start(seed);
        return 0;
    }
    if (g.state == GS_OVER) {        /* margen para no saltarse el resultado */
        snd_play(SFX_SHOT);
        return 0;
    }
    if (g.reload_t)
        return 0;

    g.live_round = g.ammo > 0;
    if (g.live_round) {
        g.ammo--;
        g.shots++;
        snd_play(SFX_SHOT);
    } else {
        snd_play(SFX_EMPTY);
    }
    return 1;                        /* sin balas tambien: para recargar */
}

void game_shot(int on_screen, int x, int y)
{
    if (g.state != GS_PLAY)
        return;

    int live = g.live_round;
    g.live_round = 0;

    if (!on_screen) {                /* fuera de la pantalla: recargar */
        if (live) {                  /* no gasta bala ni cuenta */
            g.shots--;
            g.ammo++;
        }
        game_reload();
        return;
    }
    if (!live) {
        message(T("RELOAD!", "RECARGA!"));
        return;
    }

    g.mark_x = x;
    g.mark_y = y;
    g.mark_t = fps() / 2;
    g.mark_points = 0;
    if (!g.alive)
        return;

    int dx = x - g.x16 / 16, dy = y - g.y;
    int d2 = dx * dx + dy * dy;
    if (d2 > (R_OUT + 2) * (R_OUT + 2))
        return;

    int points = d2 <= R_IN * R_IN ? 100 : d2 <= R_MID * R_MID ? 60 : 30;
    points += 50 * g.life / g.life_max;        /* prima por rapidez */
    g.score += points;
    g.hits++;
    g.mark_points = points;
    g.alive = 0;
    g.wait_t = fps() / 2;
    snd_play(SFX_HIT);
}

/* ------------------------------------------------------------------ */

static void draw_target(int x, int y)
{
    draw_disc(x, y, R_OUT, RED);
    draw_disc(x, y, R_MID, WHITE);
    draw_disc(x, y, R_IN, RED);
    gpu_rect(x - 1, y - 1, 3, 3, YELLOW);
}

static void draw_title(int calibrated)
{
    print_center(36, YELLOW, T("TARGET PRACTICE", "TIRO A LA DIANA"));
    draw_target(SCREEN_W / 2, 74);
    print_center(104, WHITE, T("20 TARGETS - 6 ROUNDS", "20 DIANAS - 6 BALAS"));
    print_center(118, WHITE, T("SHOOT OFF SCREEN TO RELOAD",
                               "DISPARA FUERA PARA RECARGAR"));
    print_center(130, WHITE, T("(OR PRESS B)", "(O PULSA B)"));
    if (g.blink & 32)
        print_center(152, GREEN, T("SHOOT TO START", "DISPARA PARA EMPEZAR"));
    print_center(170, CYAN, T("BEST SCORE %d", "RECORD %d"), g.best);
    if (!calibrated)
        print_center(188, RGB(0x90, 0x90, 0x90), T("TIP: CALIBRATE THE GUN FIRST",
                                            "CONSEJO: CALIBRA ANTES"));
    gpu_text(16, screen_h - 20, WHITE, T("A:SCREEN", "A:PANTALLA"));
}

static void draw_play(void)
{
    gpu_rect(0, screen_h - 28, SCREEN_W, 28, GROUND);
    print(16, 28, WHITE, T("SCORE %d", "PUNTOS %d"), g.score);
    print(208, 28, WHITE, T("TARGET %02d/%d", "DIANA %02d/%d"), g.num, TARGETS);

    if (g.alive) {
        int x = g.x16 / 16;
        draw_target(x, g.y);
        gpu_rect(x - R_OUT, g.y + R_OUT + 3, 2 * R_OUT * g.life / g.life_max, 2, CYAN);
    }
    if (g.mark_t) {
        draw_cross(g.mark_x, g.mark_y, 6, YELLOW);
        if (g.mark_points) {
            int x = g.mark_x + 8 > SCREEN_W - 40 ? SCREEN_W - 40 : g.mark_x + 8;
            print(x, g.mark_y - 14, YELLOW, "+%d", g.mark_points);
        }
    }
    if (g.msg_t)
        print_center(screen_h / 2 - 4, YELLOW, "%s", g.msg);

    for (int i = 0; i < AMMO; i++) {
        uint32_t color = i < g.ammo ? YELLOW : DIM;
        gpu_rect(17 + i * 9, screen_h - 23, 3, 3, color);
        gpu_rect(16 + i * 9, screen_h - 20, 5, 10, color);
    }
    if (g.reload_t)
        gpu_text(80, screen_h - 19, WHITE, T("RELOADING", "RECARGANDO"));
    else if (!g.ammo && (g.blink & 16))
        gpu_text(80, screen_h - 19, RED, T("SHOOT OFF SCREEN!", "DISPARA FUERA!"));
}

static void draw_over(void)
{
    int accuracy = g.shots ? g.hits * 100 / g.shots : 0;

    print_center(44, YELLOW, T("GAME OVER", "FIN DE LA PARTIDA"));
    print_center(76, WHITE, T("SCORE %d", "PUNTOS %d"), g.score);
    print_center(94, WHITE, T("HITS %d/%d", "ACIERTOS %d/%d"), g.hits, TARGETS);
    print_center(108, WHITE, T("ACCURACY %d%%", "PRECISION %d%%"), accuracy);
    print_center(126, CYAN, T("BEST SCORE %d", "RECORD %d"), g.best);
    if (g.new_best && (g.blink & 16))
        print_center(144, GREEN, T("NEW RECORD!", "NUEVO RECORD!"));
    if (g.over_t > fps())
        print_center(168, WHITE, T("SHOOT TO PLAY AGAIN", "DISPARA PARA REPETIR"));
    gpu_text(16, screen_h - 20, WHITE, T("A:SCREEN", "A:PANTALLA"));
}

void game_draw(int calibrated, int gun_present)
{
    gpu_clear(SKY);
    switch (g.state) {
    case GS_TITLE: draw_title(calibrated); break;
    case GS_PLAY:  draw_play();            break;
    default:       draw_over();            break;
    }
    if (!gun_present)
        print_center(screen_h - 40, RED, T("CONNECT THE GUN", "CONECTA LA PISTOLA"));
}
