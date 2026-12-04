/*
 * Dificultad progresiva y movimientos. Todo en enteros: posiciones en 24.8 y
 * angulos de 16 bits (65536 = una vuelta).
 */
#include "levels.h"

/* Un cuarto de seno, amplitud 256 */
static const uint16_t sine_q[65] = {
    0, 6, 13, 19, 25, 31, 38, 44, 50, 56, 62, 68, 74, 80, 86, 92, 98, 104, 109,
    115, 121, 126, 132, 137, 142, 147, 152, 157, 162, 167, 172, 177, 181, 185,
    190, 194, 198, 202, 206, 209, 213, 216, 220, 223, 226, 229, 231, 234, 237,
    239, 241, 243, 245, 247, 248, 250, 251, 252, 253, 254, 255, 255, 256, 256,
    256
};

static int sin16(uint16_t a)
{
    int i = (a >> 8) & 63;

    switch (a >> 14) {
    case 0:  return sine_q[i];
    case 1:  return sine_q[64 - i];
    case 2:  return -(int)sine_q[i];
    default: return -(int)sine_q[64 - i];
    }
}

static int cos16(uint16_t a) { return sin16((uint16_t)(a + 16384)); }

/* Onda triangular -256..256, empezando en 0 y subiendo */
static int tri16(uint16_t a)
{
    int p = (uint16_t)(a + 16384);
    int v = p < 32768 ? p : 65535 - p;
    return (v - 16384) / 64;
}

static uint32_t state = 0x1234567;

void rnd_seed(uint32_t seed)
{
    state ^= seed * 2654435761u;
    if (!state)
        state = 0x1234567;
}

uint32_t rnd_next(void)
{
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}

int rnd(int n) { return n > 1 ? (int)(rnd_next() % (uint32_t)n) : 0; }

static int between(int lo, int hi) { return hi > lo ? lo + rnd(hi - lo + 1) : (lo + hi) / 2; }

void level_spec(int level, level_t *s)
{
    int i = level - 1;

    s->movement = level >= 28 ? MV_COUNT : i / 3;
    s->targets  = level < 3 ? 1 : level < 10 ? 2 : level < 20 ? 3 : 4;
    s->bad      = level < 5 ? 0 : level < 13 ? 1 : level < 21 ? 2 : 3;
    s->goal     = 5 + level / 3;
    /* de 3,0 s por diana en el primero a 1,7 s en el ultimo, mas 3 de margen */
    s->seconds  = s->goal * (300 - i * 130 / (LEVELS - 1)) / 100 + 3;
    s->radius   = 18 - i * 7 / (LEVELS - 1);
    s->speed    = level < 4 ? 0 : 32 + (level - 4) * 88 / (LEVELS - 4);
    s->life_ms  = level < 10 ? 0 : 5000 - (level - 10) * 2500 / (LEVELS - 10);
}

static int pick_movement(const level_t *s, int kind)
{
    int newest = s->movement;

    if (newest == MV_STILL)
        return MV_STILL;
    if (kind != OB_TARGET) {         /* los prohibidos, movimientos sencillos */
        static const uint8_t simple[4] = { MV_SLIDE, MV_PINGPONG, MV_WAVE, MV_CIRCLE };
        int n = newest >= MV_CIRCLE ? 4 : newest >= MV_WAVE ? 3 : newest >= MV_PINGPONG ? 2 : 1;
        return simple[rnd(n)];
    }
    if (newest == MV_COUNT)
        return MV_SLIDE + rnd(MV_COUNT - MV_SLIDE);
    if (rnd(100) < 65)
        return newest;               /* sobre todo el que se estrena */
    return MV_SLIDE + rnd(newest);   /* o uno de los anteriores */
}

static int overlaps(const object_t *o, const object_t *others, int x, int y)
{
    for (int i = 0; i < MAX_OBJECTS; i++) {
        const object_t *p = &others[i];
        if (p == o || !p->alive)
            continue;
        int dx = x - p->x, dy = y - p->y, d = o->r + p->r + 6;
        if (dx * dx + dy * dy < d * d)
            return 1;
    }
    return 0;
}

static void place(object_t *o)
{
    switch (o->move) {
    case MV_WAVE:
        o->x = o->fx >> 8;
        o->y = o->cy + o->ay * sin16(o->phase) / 256;
        break;
    case MV_ZIGZAG:
        o->x = o->fx >> 8;
        o->y = o->cy + o->ay * tri16(o->phase) / 256;
        break;
    case MV_CIRCLE:
        o->x = o->cx + o->ax * cos16(o->phase) / 256;
        o->y = o->cy + o->ax * sin16(o->phase) / 256;
        break;
    case MV_EIGHT:
        o->x = o->cx + o->ax * sin16(o->phase) / 256;
        o->y = o->cy + o->ay * sin16((uint16_t)(o->phase * 2)) / 256;
        break;
    case MV_SPIRAL: {
        /* el radio crece y se encoge mientras gira */
        int r = 8 + (o->ax - 8) * (256 + tri16(o->phase2)) / 512;
        o->x = o->cx + r * cos16(o->phase) / 256;
        o->y = o->cy + r * sin16(o->phase) / 256;
        break;
    }
    default:
        o->x = o->fx >> 8;
        o->y = o->fy >> 8;
        break;
    }
}

/* Velocidad angular para recorrer un circulo de radio r a 'speed' px/s */
static uint16_t angular(int speed, int r, int fps)
{
    return (uint16_t)(speed * 10430 / (r * fps));
}

void object_spawn(object_t *o, int kind, const level_t *s, int level, const field_t *f,
                  int fps, const object_t *others, int avoid_x, int avoid_y)
{
    o->kind  = kind;
    o->r     = kind == OB_TARGET ? s->radius : s->radius > 14 ? 14 : s->radius;
    o->move  = pick_movement(s, kind);
    o->alive = 0;
    o->wait  = 0;

    int speed = s->speed * (kind == OB_TARGET ? 5 : 4) / 5;
    int xmin = f->xmin + o->r, xmax = f->xmax - o->r;
    int ymin = f->ymin + o->r, ymax = f->ymax - o->r;
    int half_h = (ymax - ymin) / 2;
    int32_t v = speed * 256 / fps;
    int sx = rnd(2) ? 1 : -1, sy = rnd(2) ? 1 : -1;

    for (int tries = 0; tries < 24; tries++) {
        o->phase = (uint16_t)rnd_next();
        o->phase2 = (uint16_t)rnd_next();
        o->dphase = o->dphase2 = 0;
        o->vx = o->vy = 0;
        o->ax = o->ay = 0;
        int x = between(xmin, xmax), y = between(ymin, ymax);

        switch (o->move) {
        case MV_SLIDE:
            o->vx = sx * v;
            break;
        case MV_PINGPONG:
            o->vx = sx * v * 4 / 5;
            o->vy = sy * v * (50 + rnd(40)) / 100;
            break;
        case MV_ZIGZAG:
        case MV_WAVE:
            o->vx = sx * v * 3 / 4;
            o->ay = between(18, half_h < 36 ? half_h : 36);
            y = between(ymin + o->ay, ymax - o->ay);
            o->dphase = (uint16_t)(65536 * (speed + 40) / (fps * (o->move == MV_WAVE ? 150 : 120)));
            break;
        case MV_CIRCLE:
            o->ax = between(24, half_h < 52 ? half_h : 52);
            x = between(xmin + o->ax, xmax - o->ax);
            y = between(ymin + o->ax, ymax - o->ax);
            o->dphase = (uint16_t)(sx * angular(speed, o->ax, fps));
            break;
        case MV_EIGHT:
            o->ax = between(50, 90);
            o->ay = between(18, half_h < 40 ? half_h : 40);
            x = between(xmin + o->ax, xmax - o->ax);
            y = between(ymin + o->ay, ymax - o->ay);
            o->dphase = (uint16_t)(sx * angular(speed * 4 / 5, o->ax, fps));
            break;
        case MV_SPIRAL:
            o->ax = between(34, half_h < 62 ? half_h : 62);
            x = between(xmin + o->ax, xmax - o->ax);
            y = between(ymin + o->ax, ymax - o->ax);
            o->dphase = (uint16_t)(sx * angular(speed, o->ax * 2 / 3, fps));
            o->dphase2 = (uint16_t)(65536 / (fps * 3));
            break;
        case MV_JUMP:
            /* de 1,3 s a 0,8 s en cada sitio */
            o->period = fps * (130 - (level > 20 ? level - 20 : 0) * 5) / 100;
            o->timer = o->period;
            break;
        default:
            break;
        }

        o->cx = x;
        o->cy = y;
        o->fx = (int32_t)x << 8;
        o->fy = (int32_t)y << 8;
        place(o);

        int dx = o->x - avoid_x, dy = o->y - avoid_y;
        if (!overlaps(o, others, o->x, o->y) && dx * dx + dy * dy > 40 * 40)
            break;
    }

    o->life = 0;
    if (kind == OB_TARGET && s->life_ms)
        o->life = fps * s->life_ms / 1000;
    if (kind != OB_TARGET)           /* los prohibidos van cambiando de sitio */
        o->life = fps * (4 + rnd(3));
    o->alive = 1;
}

static void bounce(int32_t *pos, int32_t *vel, int lo, int hi)
{
    if (*pos < (int32_t)lo << 8) {
        *pos = (int32_t)lo << 8;
        *vel = *vel < 0 ? -*vel : *vel;
    }
    if (*pos > (int32_t)hi << 8) {
        *pos = (int32_t)hi << 8;
        *vel = *vel > 0 ? -*vel : *vel;
    }
}

void object_step(object_t *o, const field_t *f, int fps, const object_t *others)
{
    if (o->move == MV_JUMP && --o->timer <= 0) {
        int x, y, tries = 0;
        do {
            x = between(f->xmin + o->r, f->xmax - o->r);
            y = between(f->ymin + o->r, f->ymax - o->r);
            int dx = x - o->x, dy = y - o->y;
            if (!overlaps(o, others, x, y) && dx * dx + dy * dy > 60 * 60)
                break;
        } while (++tries < 16);
        o->fx = (int32_t)x << 8;
        o->fy = (int32_t)y << 8;
        o->timer = o->period + rnd(fps / 4);
    }

    o->fx += o->vx;
    o->fy += o->vy;
    o->phase = (uint16_t)(o->phase + o->dphase);
    o->phase2 = (uint16_t)(o->phase2 + o->dphase2);
    if (o->vx)
        bounce(&o->fx, &o->vx, f->xmin + o->r, f->xmax - o->r);
    if (o->vy)
        bounce(&o->fy, &o->vy, f->ymin + o->r, f->ymax - o->r);
    place(o);
}
