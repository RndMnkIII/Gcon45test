/*
 * Tiro a la diana: 30 niveles, varias dianas en movimiento, objetos que no hay
 * que tocar, pausa, tabla de records con iniciales y partida guardada en
 * Memory Card. Cargador de 6 balas, se recarga disparando fuera de la pantalla
 * (o con B). Todo se maneja con la pistola.
 *
 * La zona de juego no baja de la linea 203 en NTSC: en algun montaje la
 * pistola no llega a leer la parte inferior.
 */
#include "ui.h"
#include "snd.h"
#include "card.h"
#include "levels.h"
#include "game.h"

#define AMMO         6
#define START_LIVES  3
#define MAX_LIVES    5
#define MAX_SCORE    999990
#define MAX_TARGETS  4
#define MAX_BAD      3

#ifndef START_LEVEL
#define START_LEVEL  1              /* otro valor solo para pruebas */
#endif

/* Bits del mando normal */
#define PAD_START    (1u << 3)
#define PAD_UP       (1u << 4)
#define PAD_RIGHT    (1u << 5)
#define PAD_DOWN     (1u << 6)
#define PAD_LEFT     (1u << 7)
#define PAD_CROSS    (1u << 14)

#define SKY     RGB(0x10, 0x20, 0x48)
#define GROUND  RGB(0x18, 0x38, 0x18)
#define GREY    RGB(0x90, 0x90, 0x90)
#define GOLD    RGB(0xF8, 0xD0, 0x00)
#define DARK    RGB(0x20, 0x18, 0x00)
#define ORANGE  RGB(0xF8, 0x90, 0x00)
#define PANEL   RGB(0x28, 0x40, 0x78)
#define PANEL_S RGB(0x60, 0x80, 0xC8)

/* Rejilla de iniciales: 8 x 5 */
#define KEY_COLS     8
#define KEY_ROWS     5
#define KEY_W        32
#define KEY_H        24
#define KEY_X        32
#define KEY_SPACE    37
#define KEY_DEL      38
#define KEY_OK       39
static const char key_chars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.";

enum { GS_MENU, GS_TABLE, GS_INTRO, GS_PLAY, GS_PAUSE, GS_CLEAR, GS_FAIL, GS_OVER, GS_ENTRY };

enum { OP_NONE, OP_AUTOLOAD, OP_LOAD, OP_SAVE, OP_SAVE_EXIT };

enum {
    B_NEW, B_CONT, B_TABLE, B_SAVE, B_LOAD, B_BACK, B_RESUME, B_SAVE_EXIT,
    B_EXIT, B_NEXT, B_RETRY, B_MENU, B_CONTINUE
};

typedef struct {
    int id, x, y, w, enabled;
    char label[30];
} button_t;

#define BUTTON_H 18
#define MAX_BUTTONS 5

/* Lo que se conserva al salir del juego (y se guarda en la tarjeta) */
static save_t store = {
    .rec = {
        { 100000, "RND", 15 }, { 90000, "MNK", 14 }, { 80000, "III", 13 },
        {  70000, "POC", 12 }, { 60000, "KET", 11 }, { 50000, "ANA",  9 },
        {  40000, "LOG",  8 }, { 30000, "IZE",  6 }, { 20000, "R..",  4 },
        {  10000, "PSX",  3 },
    },
};
static uint32_t ended[8];            /* partidas acabadas: no se continuan */
static int ended_n;
static int autoload_done;

static struct {
    int state, state_t;
    uint32_t blink;

    /* partida */
    int level, score, lives, combo, shots, hits;
    uint32_t id;
    int won;

    /* nivel */
    level_t spec;
    int level_hits, clean, time_left, ready_t, no_gun_t;
    int ammo, reload_t, live_round;
    object_t obj[MAX_OBJECTS];
    int bonus_time, bonus_clean, extra_life;

    /* marca del ultimo disparo y aviso */
    int mark_t, mark_x, mark_y, mark_points;
    int msg_t;
    const char *msg;

    /* menus */
    int shot_state;                  /* pantalla que pidio el destello */
    int sel, pad_used;
    int table_from_game, table_new;  /* fila recien entrada, -1 = ninguna */
    char name[3];
    int name_len;

    /* tarjeta */
    int op, op_delay;
    int card_result, card_slot, card_was_load, card_msg_t;
} g;

static int fps(void)       { return screen_h == 256 ? 50 : 60; }
static int field_bottom(void) { return screen_h == 256 ? 224 : 203; }

static field_t field(void)
{
    field_t f = { 4, SCREEN_W - 4, 50, field_bottom() };
    return f;
}

static int level_mult(int level) { return 1 + (level - 1) / 6; }

/* Factor de combo en medios: x1, x1,5 (5 seguidas), x2 (10 seguidas) */
static int combo_half(void) { return g.combo >= 10 ? 4 : g.combo >= 5 ? 3 : 2; }

static void add_score(int delta)
{
    g.score += delta;
    if (g.score > MAX_SCORE)
        g.score = MAX_SCORE;
    if (g.score < 0)
        g.score = 0;
}

static void message(const char *s, int tenths)
{
    g.msg = s;
    g.msg_t = fps() * tenths / 10;
}

/* ------------------------------------------------------------- records */

static int same_record(const record_t *a, const record_t *b)
{
    return a->score == b->score && a->level == b->level && a->name[0] == b->name[0] &&
           a->name[1] == b->name[1] && a->name[2] == b->name[2];
}

/* Devuelve la fila donde queda, o -1 si no entra */
static int table_insert(record_t *t, const record_t *r)
{
    for (int i = 0; i < SAVE_RECORDS; i++)
        if (same_record(&t[i], r))
            return i;
    for (int i = 0; i < SAVE_RECORDS; i++)
        if (r->score > t[i].score) {
            for (int j = SAVE_RECORDS - 1; j > i; j--)
                t[j] = t[j - 1];
            t[i] = *r;
            return i;
        }
    return -1;
}

static int qualifies(void) { return (uint32_t)g.score > store.rec[SAVE_RECORDS - 1].score; }

static int rank_of(int score)
{
    int i = 0;
    while (i < SAVE_RECORDS && store.rec[i].score >= (uint32_t)score)
        i++;
    return i;
}

static int was_ended(uint32_t id)
{
    for (int i = 0; i < 8; i++)
        if (ended[i] == id)
            return 1;
    return 0;
}

/* ------------------------------------------------------------- tarjeta */

static void set_state(int s);

static void card_request(int op)
{
    g.op = op;
    g.op_delay = 3;                  /* que el aviso llegue a verse */
    g.card_msg_t = 0;
}

static void keep_continue(save_t *to, const save_t *from)
{
    to->cont_valid = from->cont_valid;
    to->cont_level = from->cont_level;
    to->cont_lives = from->cont_lives;
    to->cont_combo = from->cont_combo;
    to->cont_score = from->cont_score;
    to->cont_id    = from->cont_id;
    to->cont_shots = from->cont_shots;
    to->cont_hits  = from->cont_hits;
}

static void card_run(void)
{
    static save_t disk, out;
    int op = g.op, slot = 0, r;

    g.op = OP_NONE;
    r = card_load(&disk, &slot);

    if (op == OP_SAVE || op == OP_SAVE_EXIT) {
        if (r != CARD_NEWER && r != CARD_ERROR) {
            out = store;
            if (r == CARD_OK) {      /* no perder lo que ya habia guardado */
                for (int i = 0; i < SAVE_RECORDS; i++)
                    table_insert(out.rec, &disk.rec[i]);
                if (!out.cont_valid && disk.cont_valid && !was_ended(disk.cont_id))
                    keep_continue(&out, &disk);
            }
            r = card_save(&out, &slot);
            if (r == CARD_OK)
                store = out;
        }
        g.card_was_load = 0;
    } else {
        if (r == CARD_OK) {
            for (int i = 0; i < SAVE_RECORDS; i++)
                table_insert(store.rec, &disk.rec[i]);
            /* al cargar a mano manda la tarjeta; sola no pisa la de ahora */
            if (disk.cont_valid && !was_ended(disk.cont_id) &&
                (op == OP_LOAD || !store.cont_valid))
                keep_continue(&store, &disk);
        }
        g.card_was_load = 1;
    }

    g.card_result = r;
    g.card_slot = slot;
    /* la carga automatica no molesta si no hay nada que cargar */
    g.card_msg_t = (op == OP_AUTOLOAD && r != CARD_OK) ? 0 : fps() * 5;
    if (op == OP_SAVE_EXIT && r == CARD_OK)
        set_state(GS_MENU);
    if (r == CARD_OK && op != OP_AUTOLOAD)
        snd_play(SFX_RELOAD);
}

static const char *card_text(void)
{
    switch (g.card_result) {
    case CARD_OK:
        if (g.card_was_load)
            return T("LOADED FROM CARD - SLOT %d", "CARGADO DE LA RANURA %d");
        return T("SAVED TO CARD - SLOT %d", "GUARDADO EN LA RANURA %d");
    case CARD_NONE:        return T("NO MEMORY CARD", "NO HAY MEMORY CARD");
    case CARD_UNFORMATTED: return T("CARD NOT FORMATTED", "TARJETA SIN FORMATO");
    case CARD_NO_SAVE:     return T("NO SAVED DATA ON CARD", "NO HAY DATOS GUARDADOS");
    case CARD_FULL:        return T("CARD FULL: 1 BLOCK NEEDED", "TARJETA LLENA: FALTA 1 BLOQUE");
    case CARD_BAD_DIR:     return T("CARD DIRECTORY DAMAGED", "DIRECTORIO DE TARJETA DA~ADO");
    case CARD_NEWER:       return T("SAVE FROM A NEWER VERSION", "PARTIDA DE VERSION POSTERIOR");
    case CARD_BAD_SAVE:    return T("SAVED DATA IS DAMAGED", "DATOS GUARDADOS DA~ADOS");
    default:               return T("MEMORY CARD ERROR", "ERROR DE MEMORY CARD");
    }
}

/* --------------------------------------------------------------- flujo */

static void set_state(int s)
{
    g.state = s;
    g.state_t = 0;
    g.sel = 0;
    g.mark_t = g.msg_t = 0;
    g.live_round = 0;
}

void game_reset(void)
{
    set_state(GS_MENU);
    g.op = OP_NONE;
    g.card_msg_t = 0;
}

void game_enter(void)
{
    if (!autoload_done) {
        autoload_done = 1;
        card_request(OP_AUTOLOAD);
    }
}

/* Punto de continuacion: la partida tal como esta al empezar el nivel */
static void checkpoint(void)
{
    store.cont_valid = 1;
    store.cont_level = (uint8_t)g.level;
    store.cont_lives = (uint8_t)g.lives;
    store.cont_combo = (uint8_t)(g.combo > 255 ? 255 : g.combo);
    store.cont_score = (uint32_t)g.score;
    store.cont_id    = g.id;
    store.cont_shots = (uint16_t)g.shots;
    store.cont_hits  = (uint16_t)g.hits;
}

static void intro(void)
{
    level_spec(g.level, &g.spec);
    checkpoint();
    set_state(GS_INTRO);
    g.card_msg_t = 0;
}

static void new_game(void)
{
    g.level = START_LEVEL;
    g.score = g.combo = g.shots = g.hits = 0;
    g.lives = START_LIVES;
    g.id = rnd_next() | 1;
    g.won = 0;
    intro();
}

static void continue_game(void)
{
    g.level = store.cont_level;
    g.lives = store.cont_lives;
    g.combo = store.cont_combo;
    g.score = (int)(store.cont_score > MAX_SCORE ? MAX_SCORE : store.cont_score);
    g.id    = store.cont_id;
    g.shots = store.cont_shots;
    g.hits  = store.cont_hits;
    g.won = 0;
    intro();
}

static void start_level(void)
{
    g.level_hits = 0;
    g.clean = 1;
    g.time_left = g.spec.seconds * fps();
    g.ready_t = fps();
    g.no_gun_t = 0;
    g.ammo = AMMO;
    g.reload_t = 0;
    set_state(GS_PLAY);
    g.card_msg_t = 0;
    for (int i = 0; i < MAX_OBJECTS; i++) {
        g.obj[i].alive = 0;
        g.obj[i].wait = i < MAX_TARGETS ? i * fps() / 8 : fps() / 2 + i * fps() / 10;
    }
    message(T("READY!", "PREPARADO!"), 10);
    snd_play(SFX_START);
}

static void game_finished(void)
{
    store.cont_valid = 0;
    ended[ended_n++ & 7] = g.id;
}

static void level_clear(void)
{
    int m = level_mult(g.level);

    g.bonus_time = g.time_left / fps() * 100 * m;
    g.bonus_clean = g.clean ? 2000 * m : 0;
    add_score(g.bonus_time + g.bonus_clean);

    g.extra_life = (g.level == 10 || g.level == 20) && g.lives < MAX_LIVES;
    if (g.extra_life)
        g.lives++;

    if (g.level == LEVELS) {
        g.won = 1;
        game_finished();
        set_state(GS_OVER);
    } else {
        g.level++;
        checkpoint();
        set_state(GS_CLEAR);
    }
    snd_play(SFX_LEVEL);
}

static void level_fail(void)
{
    g.combo = 0;
    if (--g.lives <= 0) {
        game_finished();
        set_state(GS_OVER);
        snd_play(SFX_OVER);
    } else {
        checkpoint();
        set_state(GS_FAIL);
        snd_play(SFX_BAD);
    }
}

static void pause_game(void)
{
    set_state(GS_PAUSE);
}

static void resume_game(void)
{
    set_state(GS_PLAY);
    g.card_msg_t = 0;
    g.ready_t = fps() / 2;
    message(T("READY!", "PREPARADO!"), 5);
}

static void to_table(int from_game, int row)
{
    set_state(GS_TABLE);
    g.table_from_game = from_game;
    g.table_new = row;
    g.card_msg_t = 0;
}

/* ------------------------------------------------------------- botones */

static void add_button(button_t *b, int *n, int id, int x, int y, int w, const char *label,
                       int enabled)
{
    button_t *p = &b[(*n)++];
    int i = 0;

    p->id = id;
    p->x = x;
    p->y = y;
    p->w = w;
    p->enabled = enabled;
    while (label[i] && i < (int)sizeof p->label - 1) {
        p->label[i] = label[i];
        i++;
    }
    p->label[i] = 0;
}

#define WIDE(id, y, label, on) add_button(b, &n, id, 40, y, 240, label, on)

static int buttons(button_t *b)
{
    int n = 0;

    switch (g.state) {
    case GS_MENU: {
        char label[30];
        const char *c = T("CONTINUE (LEVEL ", "CONTINUAR (NIVEL ");
        int i = 0;

        WIDE(B_NEW, 56, T("NEW GAME", "NUEVA PARTIDA"), 1);
        if (store.cont_valid) {
            while (*c)
                label[i++] = *c++;
            if (store.cont_level >= 10)
                label[i++] = (char)('0' + store.cont_level / 10);
            label[i++] = (char)('0' + store.cont_level % 10);
            label[i++] = ')';
            label[i] = 0;
            WIDE(B_CONT, 78, label, 1);
        } else {
            WIDE(B_CONT, 78, T("CONTINUE", "CONTINUAR"), 0);
        }
        WIDE(B_TABLE, 100, T("HIGH SCORES", "RECORDS"), 1);
        WIDE(B_SAVE, 122, T("SAVE TO MEMORY CARD", "GUARDAR EN MEMORY CARD"), 1);
        WIDE(B_LOAD, 144, T("LOAD FROM MEMORY CARD", "CARGAR DE MEMORY CARD"), 1);
        break;
    }
    case GS_TABLE:
        if (g.table_from_game) {
            add_button(b, &n, B_SAVE, 16, 180, 192, T("SAVE TO CARD", "GUARDAR EN TARJETA"), 1);
            add_button(b, &n, B_MENU, 216, 180, 88, T("MENU", "MENU"), 1);
        } else {
            add_button(b, &n, B_BACK, 100, 180, 120, T("BACK", "VOLVER"), 1);
        }
        break;
    case GS_PAUSE:
        WIDE(B_RESUME, 90, T("RESUME", "SEGUIR"), 1);
        WIDE(B_SAVE_EXIT, 116, T("SAVE AND EXIT", "GUARDAR Y SALIR"), 1);
        WIDE(B_EXIT, 142, T("EXIT TO MENU", "SALIR AL MENU"), 1);
        break;
    case GS_CLEAR:
        WIDE(B_NEXT, 114, T("NEXT LEVEL", "SIGUIENTE NIVEL"), 1);
        WIDE(B_SAVE, 136, T("SAVE TO MEMORY CARD", "GUARDAR EN MEMORY CARD"), 1);
        WIDE(B_MENU, 158, T("MENU", "MENU"), 1);
        break;
    case GS_FAIL:
        WIDE(B_RETRY, 96, T("TRY AGAIN", "REINTENTAR"), 1);
        WIDE(B_SAVE, 120, T("SAVE TO MEMORY CARD", "GUARDAR EN MEMORY CARD"), 1);
        WIDE(B_MENU, 144, T("MENU", "MENU"), 1);
        break;
    case GS_OVER:
        WIDE(B_CONTINUE, 150, T("CONTINUE", "CONTINUAR"), 1);
        break;
    default:
        break;
    }
    return n;
}

static void activate(int id)
{
    switch (id) {
    case B_NEW:       new_game();                          break;
    case B_CONT:      continue_game();                     break;
    case B_TABLE:     to_table(0, -1);                     break;
    case B_SAVE:      card_request(OP_SAVE);               break;
    case B_LOAD:      card_request(OP_LOAD);               break;
    case B_BACK:
    case B_MENU:
    case B_EXIT:      set_state(GS_MENU);                  break;
    case B_RESUME:    resume_game();                       break;
    case B_SAVE_EXIT: card_request(OP_SAVE_EXIT);          break;
    case B_NEXT:
    case B_RETRY:     intro();                             break;
    case B_CONTINUE:
        if (qualifies()) {
            set_state(GS_ENTRY);
            g.name_len = 0;
            g.sel = 0;
        } else {
            to_table(1, -1);
        }
        break;
    default:
        break;
    }
}

/* ------------------------------------------------------------ iniciales */

static int key_y(void) { return screen_h == 256 ? 82 : 74; }

static void entry_delete(void)
{
    if (g.name_len) {
        g.name_len--;
        snd_play(SFX_EMPTY);
    }
}

static void entry_key(int key)
{
    if (key == KEY_DEL) {
        entry_delete();
    } else if (key == KEY_OK) {
        if (!g.name_len)
            return;
        record_t r;
        r.score = (uint32_t)g.score;
        r.level = (uint8_t)g.level;
        for (int i = 0; i < 3; i++)
            r.name[i] = i < g.name_len ? g.name[i] : ' ';
        to_table(1, table_insert(store.rec, &r));
        snd_play(SFX_LEVEL);
    } else if (g.name_len < 3) {
        g.name[g.name_len++] = key == KEY_SPACE ? ' ' : key_chars[key];
        snd_play(SFX_HIT);
        if (g.name_len == 3)
            g.sel = KEY_OK;
    }
}

/* ------------------------------------------------------------- disparos */

static void reload(void)
{
    if (g.state != GS_PLAY || g.reload_t || g.ammo == AMMO)
        return;
    g.reload_t = fps() * 2 / 5;
    snd_play(SFX_RELOAD);
}

static void mark(int x, int y, int points)
{
    g.mark_x = x;
    g.mark_y = y;
    g.mark_points = points;
    g.mark_t = fps() * 3 / 5;
}

static void play_shot(int x, int y)
{
    int best = -1, best_d = 0x7FFFFFFF;

    /* primero las dianas (la mas centrada); luego los prohibidos */
    for (int i = 0; i < MAX_OBJECTS; i++) {
        const object_t *o = &g.obj[i];
        if (!o->alive || o->kind != OB_TARGET)
            continue;
        int dx = x - o->x, dy = y - o->y, d = dx * dx + dy * dy;
        if (d <= (o->r + 2) * (o->r + 2) && d < best_d) {
            best_d = d;
            best = i;
        }
    }
    if (best >= 0) {
        object_t *o = &g.obj[best];
        int third = o->r / 3;
        int ring = best_d <= (third + 1) * (third + 1) ? 500
                 : best_d <= 4 * (third + 1) * (third + 1) ? 300 : 200;

        g.combo++;
        int points = ring * level_mult(g.level) * combo_half() / 2;
        add_score(points);
        mark(x, y, points);
        o->alive = 0;
        o->wait = fps() * 2 / 5;
        g.hits++;
        g.level_hits++;
        snd_play(SFX_HIT);
        if (g.level_hits >= g.spec.goal)
            level_clear();
        return;
    }

    for (int i = 0; i < MAX_OBJECTS; i++) {
        object_t *o = &g.obj[i];
        if (!o->alive || o->kind == OB_TARGET)
            continue;
        int dx = x - o->x, dy = y - o->y;
        if (dx * dx + dy * dy > o->r * o->r)
            continue;
        int penalty = (o->kind == OB_BOMB ? 1000 : 500) * level_mult(g.level);
        add_score(-penalty);
        mark(x, y, -penalty);
        message(o->kind == OB_BOMB ? T("BOOM!", "BOOM!")
                                   : T("NOT THAT ONE!", "A ESE NO!"), 8);
        o->alive = 0;
        o->wait = fps();
        g.combo = 0;
        g.clean = 0;
        snd_play(SFX_BAD);
        return;
    }

    mark(x, y, 0);                   /* fallo */
    g.combo = 0;
    g.clean = 0;
}

int game_trigger(uint32_t seed)
{
    rnd_seed(seed);
    if (g.op)
        return 0;

    if (g.state == GS_INTRO) {
        if (g.state_t > fps() / 3)
            start_level();
        return 0;
    }
    if (g.state == GS_PLAY) {
        if (g.ready_t || g.reload_t)
            return 0;
        g.live_round = g.ammo > 0;
        if (g.live_round) {
            g.ammo--;
            g.shots++;
            snd_play(SFX_SHOT);
        } else {
            snd_play(SFX_EMPTY);
        }
        g.shot_state = GS_PLAY;
        return 1;                    /* sin balas tambien: para recargar */
    }

    /* menus: margen para no saltarse un resultado sin querer */
    int guard = (g.state == GS_CLEAR || g.state == GS_FAIL || g.state == GS_OVER ||
                 g.state == GS_ENTRY) ? fps() * 4 / 5 : fps() / 5;
    if (g.state_t < guard)
        return 0;
    snd_play(SFX_SHOT);
    g.shot_state = g.state;
    return 1;
}

void game_shot(int on_screen, int x, int y)
{
    if (g.state != g.shot_state || g.op)
        return;                      /* ha cambiado mientras tanto */

    if (g.state == GS_PLAY) {
        int live = g.live_round;
        g.live_round = 0;
        if (!on_screen) {            /* fuera de la pantalla: recargar */
            if (live) {              /* no gasta bala ni cuenta */
                g.shots--;
                g.ammo++;
            }
            reload();
        } else if (!live) {
            message(T("RELOAD!", "RECARGA!"), 6);
        } else {
            play_shot(x, y);
        }
        return;
    }
    if (!on_screen)
        return;

    if (g.state == GS_ENTRY) {
        int dx = x - KEY_X, dy = y - key_y();
        if (dx >= 0 && dy >= 0 && dx < KEY_COLS * KEY_W && dy < KEY_ROWS * KEY_H)
            entry_key(dy / KEY_H * KEY_COLS + dx / KEY_W);
        return;
    }

    button_t b[MAX_BUTTONS];
    int n = buttons(b);
    for (int i = 0; i < n; i++)
        if (b[i].enabled && x >= b[i].x - 4 && x <= b[i].x + b[i].w + 4 &&
            y >= b[i].y - 2 && y <= b[i].y + BUTTON_H + 2) {
            activate(b[i].id);
            return;
        }
}

int game_button_a(void)
{
    if (g.op)
        return 1;
    switch (g.state) {
    case GS_MENU:  return 0;                     /* siguiente pantalla */
    case GS_PLAY:  pause_game();        break;
    case GS_PAUSE: resume_game();       break;
    case GS_ENTRY: entry_delete();      break;
    case GS_OVER:                       break;   /* no saltarse los records */
    default:       set_state(GS_MENU);  break;
    }
    return 1;
}

void game_button_b(void)
{
    if (g.state == GS_PLAY)
        reload();
    else if (g.state == GS_ENTRY)
        entry_delete();
}

/* Cursor con la cruceta sobre los botones o la rejilla */
static void pad_move(uint16_t down)
{
    int step = (down & (PAD_UP | PAD_LEFT)) ? -1 : 1;

    if (g.state == GS_ENTRY) {
        if (down & (PAD_UP | PAD_DOWN))
            step *= KEY_COLS;
        g.sel = (g.sel + step + KEY_COLS * KEY_ROWS) % (KEY_COLS * KEY_ROWS);
        return;
    }
    button_t b[MAX_BUTTONS];
    int n = buttons(b);
    for (int i = 0; i < n; i++) {
        g.sel = (g.sel + step + n) % n;
        if (b[g.sel].enabled)
            break;
    }
}

int game_pad(uint16_t down)
{
    if (g.op || !(down & (PAD_START | PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT | PAD_CROSS)))
        return 0;

    if (down & PAD_START) {
        if (g.state == GS_PLAY || g.state == GS_PAUSE)
            game_button_a();
        return 1;
    }
    if (g.state == GS_PLAY) {
        if (down & PAD_CROSS)
            reload();
        return 1;
    }
    if (g.state == GS_INTRO) {
        if (down & PAD_CROSS)
            start_level();
        return 1;
    }
    if (down & (PAD_UP | PAD_DOWN | PAD_LEFT | PAD_RIGHT)) {
        if (g.pad_used)
            pad_move(down);
        g.pad_used = 1;              /* la primera pulsacion enseña el cursor */
    }
    if (down & PAD_CROSS) {
        g.pad_used = 1;
        if (g.state == GS_ENTRY) {
            entry_key(g.sel);
        } else {
            button_t b[MAX_BUTTONS];
            int n = buttons(b);
            if (g.sel < n && b[g.sel].enabled)
                activate(b[g.sel].id);
        }
    }
    return 1;
}

int game_in_progress(void)
{
    return g.op || (g.state != GS_MENU && g.state != GS_TABLE);
}

/* ---------------------------------------------------------------- frame */

static void play_tick(int gun_present)
{
    if (!gun_present) {
        if (++g.no_gun_t > fps())
            pause_game();            /* pistola desconectada */
        return;
    }
    g.no_gun_t = 0;

    if (g.reload_t && --g.reload_t == 0)
        g.ammo = AMMO;
    if (g.ready_t) {
        g.ready_t--;
        return;
    }
    if (--g.time_left <= 0) {
        level_fail();
        return;
    }

    field_t f = field();
    int targets = 0;
    for (int i = 0; i < MAX_TARGETS; i++)
        targets += g.obj[i].alive;

    for (int i = 0; i < MAX_OBJECTS; i++) {
        object_t *o = &g.obj[i];
        int is_target = i < MAX_TARGETS;

        if (is_target ? i >= g.spec.targets : i - MAX_TARGETS >= g.spec.bad)
            continue;
        if (o->alive) {
            object_step(o, &f, fps(), g.obj);
            if (o->life && --o->life == 0) {     /* se va sin penalizar */
                o->alive = 0;
                o->wait = fps() * 2 / 5;
                targets -= is_target;
            }
        } else if (o->wait) {
            o->wait--;
        } else if (!is_target || targets < g.spec.goal - g.level_hits) {
            int kind = is_target ? OB_TARGET
                     : (g.level >= 11 && rnd(2)) ? OB_BOMB : OB_FRIEND;
            object_spawn(o, kind, &g.spec, g.level, &f, fps(), g.obj,
                         g.mark_t ? g.mark_x : -100, g.mark_t ? g.mark_y : -100);
            targets += is_target;
        }
    }
}

void game_tick(int gun_present)
{
    g.blink++;
    g.state_t++;
    if (g.mark_t)
        g.mark_t--;
    if (g.msg_t)
        g.msg_t--;
    if (g.card_msg_t)
        g.card_msg_t--;

    if (g.op) {
        if (--g.op_delay <= 0)
            card_run();              /* bloquea mientras accede */
        return;
    }
    if (g.state == GS_PLAY)
        play_tick(gun_present);
}

/* --------------------------------------------------------------- dibujo */

static void draw_target(int x, int y, int r)
{
    draw_disc(x, y, r, RED);
    draw_disc(x, y, r * 2 / 3, WHITE);
    draw_disc(x, y, r / 3, RED);
    gpu_rect(x - 1, y - 1, 3, 3, YELLOW);
}

static void draw_friend(int x, int y, int r)
{
    int half = r / 2;

    draw_disc(x, y, r, GOLD);
    gpu_rect(x - r / 3 - 1, y - r / 3 - 1, 3, r / 3 + 1, DARK);
    gpu_rect(x + r / 3 - 1, y - r / 3 - 1, 3, r / 3 + 1, DARK);
    for (int dx = -half; dx <= half; dx++) {     /* sonrisa */
        int dy = r / 4 + (r / 3) * (half * half - dx * dx) / (half * half);
        gpu_rect(x + dx, y + dy, 1, 2, DARK);
    }
}

static void draw_bomb(int x, int y, int r)
{
    int body = r * 7 / 8;

    draw_disc(x, y + 1, body, RGB(0x78, 0x78, 0x88));
    draw_disc(x, y + 1, body - 2, RGB(0x08, 0x08, 0x08));
    draw_disc(x - body / 3, y - body / 3 + 1, body / 5, GREY);
    gpu_rect(x - 3, y - body - 2, 7, 4, GREY);   /* boquilla y mecha */
    for (int i = 0; i < 5; i++)
        gpu_rect(x + i, y - body - 3 - i / 2 - (i > 2), 2, 2, ORANGE);
    int s = (g.blink & 8) ? 2 : 1;
    gpu_rect(x + 5 - s, y - body - 7 - s, 2 * s + 1, 2 * s + 1, (g.blink & 4) ? YELLOW : RED);
}

static void draw_object(const object_t *o)
{
    if (o->move == MV_JUMP && o->timer < fps() / 4 && (g.blink & 4))
        return;                      /* parpadea antes de saltar */
    switch (o->kind) {
    case OB_TARGET: draw_target(o->x, o->y, o->r); break;
    case OB_FRIEND: draw_friend(o->x, o->y, o->r); break;
    default:        draw_bomb(o->x, o->y, o->r);   break;
    }
}

static void draw_button_box(const button_t *b, int selected)
{
    int n = 0;
    uint32_t edge = selected ? YELLOW : b->enabled ? PANEL_S : DIM;

    gpu_rect(b->x, b->y, b->w, BUTTON_H, b->enabled ? PANEL : SKY);
    gpu_rect(b->x, b->y, b->w, 1, edge);
    gpu_rect(b->x, b->y + BUTTON_H - 1, b->w, 1, edge);
    gpu_rect(b->x, b->y, 1, BUTTON_H, edge);
    gpu_rect(b->x + b->w - 1, b->y, 1, BUTTON_H, edge);
    while (b->label[n])
        n++;
    gpu_text(b->x + (b->w - n * 8) / 2, b->y + 6, b->enabled ? WHITE : GREY, b->label);
}

static void draw_buttons(void)
{
    button_t b[MAX_BUTTONS];
    int n = buttons(b);

    for (int i = 0; i < n; i++)
        draw_button_box(&b[i], g.pad_used && i == g.sel);
}

static const char *movement_name(int m)
{
    switch (m) {
    case MV_STILL:    return T("STILL TARGETS", "DIANAS QUIETAS");
    case MV_SLIDE:    return T("SLIDING", "DESLIZANTES");
    case MV_PINGPONG: return T("PING-PONG", "PING-PONG");
    case MV_ZIGZAG:   return T("ZIGZAG", "ZIGZAG");
    case MV_WAVE:     return T("WAVES", "ONDULANTES");
    case MV_CIRCLE:   return T("CIRCLES", "EN CIRCULO");
    case MV_EIGHT:    return T("FIGURE EIGHT", "EN OCHO");
    case MV_JUMP:     return T("TELEPORT", "SALTARINAS");
    case MV_SPIRAL:   return T("SPIRALS", "EN ESPIRAL");
    default:          return T("EVERYTHING AT ONCE", "TODO A LA VEZ");
    }
}

static void draw_menu(void)
{
    const record_t *top = &store.rec[0];

    print_center(28, YELLOW, T("TARGET PRACTICE", "TIRO A LA DIANA"));
    print_center(42, CYAN, "HI %06u %c%c%c", top->score, top->name[0], top->name[1], top->name[2]);
    draw_buttons();
    if (g.blink & 32)
        print_center(168, GREEN, T("SHOOT AN OPTION", "DISPARA A UNA OPCION"));
}

static void draw_intro(void)
{
    int m = level_mult(g.level);

    print_center(28, YELLOW, T("LEVEL %d / %d", "NIVEL %d / %d"), g.level, LEVELS);
    if (g.level > 3 && (g.level % 3 == 1) && g.level <= 28)
        print_center(46, (g.blink & 16) ? GREEN : WHITE, T("NEW: %s", "NUEVO: %s"),
                     movement_name(g.spec.movement));
    else
        print_center(46, WHITE, "%s", movement_name(g.spec.movement));
    print_center(62, WHITE, T("HIT %d TARGETS IN %d S", "ACIERTA %d DIANAS EN %d S"),
                 g.spec.goal, g.spec.seconds);
    draw_target(SCREEN_W / 2, 90, g.spec.radius);

    if (g.spec.bad) {
        print_center(116, RED, (g.level == 5 || g.level == 11)
                                   ? T("NEW! DO NOT SHOOT:", "NUEVO! NO DISPARES A:")
                                   : T("DO NOT SHOOT:", "NO DISPARES A:"));
        if (g.level >= 11) {
            draw_friend(104, 142, 12);
            print(122, 138, WHITE, "-%d", 500 * m);
            draw_bomb(204, 143, 12);
            print(222, 138, WHITE, "-%d", 1000 * m);
        } else {
            draw_friend(136, 142, 12);
            print(154, 138, WHITE, "-%d", 500 * m);
        }
    }
    print_center(164, CYAN, T("LIVES %d   SCORE %06d", "VIDAS %d   PUNTOS %06d"),
                 g.lives, g.score);
    if (g.blink & 32)
        print_center(182, GREEN, T("SHOOT TO START", "DISPARA PARA EMPEZAR"));
    gpu_text(16, screen_h - 20, WHITE, T("A:MENU", "A:MENU"));
}

static void draw_play(void)
{
    int total = g.spec.seconds * fps();
    int seconds = (g.time_left + fps() - 1) / fps();

    gpu_rect(0, screen_h - 28, SCREEN_W, 28, GROUND);

    for (int i = MAX_OBJECTS - 1; i >= 0; i--)   /* las dianas, encima */
        if (g.obj[i].alive)
            draw_object(&g.obj[i]);

    print(8, 26, WHITE, T("LV %02d", "NV %02d"), g.level);
    print(64, 26, YELLOW, "%06d", g.score);
    if (combo_half() > 2)
        gpu_text(128, 26, GREEN, combo_half() == 4 ? "COMBO X2" : "COMBO X1.5");
    print(248, 26, WHITE, T("LIVES %d", "VIDAS %d"), g.lives);
    gpu_rect(8, 38, 200, 4, DIM);
    gpu_rect(8, 38, 200 * g.time_left / total, 4,
             seconds > 5 ? GREEN : (g.blink & 8) ? YELLOW : RED);
    print(216, 36, WHITE, "%d/%d", g.level_hits, g.spec.goal);
    print(280, 36, seconds > 5 ? WHITE : RED, "%2dS", seconds);

    if (g.mark_t) {
        draw_cross(g.mark_x, g.mark_y, 6, YELLOW);
        if (g.mark_points) {
            int x = g.mark_x + 8 > SCREEN_W - 48 ? SCREEN_W - 48 : g.mark_x + 8;
            int y = g.mark_y - 14 < 46 ? g.mark_y + 8 : g.mark_y - 14;
            if (g.mark_points > 0)
                print(x, y, YELLOW, "+%d", g.mark_points);
            else
                print(x, y, RED, "%d", g.mark_points);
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
    gpu_text(256, screen_h - 19, GREY, T("A:PAUSE", "A:PAUSA"));
}

static void draw_pause(int gun_present)
{
    print_center(48, YELLOW, T("PAUSE", "PAUSA"));
    print_center(68, WHITE, T("LEVEL %d   SCORE %06d", "NIVEL %d   PUNTOS %06d"),
                 g.level, g.score);
    draw_buttons();
    print_center(166, GREY, T("A SAVED GAME RESTARTS THE LEVEL",
                              "LO GUARDADO REPITE EL NIVEL"));
    if (gun_present)
        gpu_text(16, screen_h - 20, WHITE, T("A:RESUME", "A:SEGUIR"));
}

static void draw_clear(void)
{
    print_center(30, GREEN, T("LEVEL %d COMPLETE!", "NIVEL %d SUPERADO!"), g.level - 1);
    print_center(48, WHITE, T("TIME BONUS %d", "PRIMA DE TIEMPO %d"), g.bonus_time);
    if (g.bonus_clean)
        print_center(62, CYAN, T("NO MISSES! %d", "SIN FALLOS! %d"), g.bonus_clean);
    print_center(80, YELLOW, T("SCORE %06d", "PUNTOS %06d"), g.score);
    if (g.extra_life && (g.blink & 16))
        print_center(96, GREEN, T("EXTRA LIFE!", "VIDA EXTRA!"));
    draw_buttons();
    gpu_text(16, screen_h - 20, WHITE, T("A:MENU", "A:MENU"));
}

static void draw_fail(void)
{
    print_center(36, RED, T("TIME IS UP", "SE ACABO EL TIEMPO"));
    print_center(56, WHITE, T("HITS %d/%d", "ACIERTOS %d/%d"), g.level_hits, g.spec.goal);
    print_center(72, YELLOW, T("LIVES LEFT %d", "TE QUEDAN %d VIDAS"), g.lives);
    draw_buttons();
    gpu_text(16, screen_h - 20, WHITE, T("A:MENU", "A:MENU"));
}

static void draw_over(void)
{
    int accuracy = g.shots ? g.hits * 100 / g.shots : 0;

    if (g.won)
        print_center(36, GREEN, T("ALL 30 LEVELS CLEARED!", "LOS 30 NIVELES SUPERADOS!"));
    else
        print_center(36, RED, T("GAME OVER", "FIN DE LA PARTIDA"));
    print_center(60, YELLOW, T("SCORE %06d", "PUNTOS %06d"), g.score);
    print_center(78, WHITE, T("LEVEL REACHED %d", "NIVEL ALCANZADO %d"), g.level);
    print_center(92, WHITE, T("HITS %d   SHOTS %d", "ACIERTOS %d   DISPAROS %d"), g.hits, g.shots);
    print_center(106, WHITE, T("ACCURACY %d%%", "PRECISION %d%%"), accuracy > 100 ? 100 : accuracy);
    if (qualifies() && (g.blink & 16))
        print_center(128, GREEN, T("YOU MADE THE TOP 10!", "ENTRAS EN EL TOP 10!"));
    draw_buttons();
}

static void draw_entry(void)
{
    int y0 = key_y();

    print_center(26, GREEN, T("NEW HIGH SCORE!", "NUEVO RECORD!"));
    print_center(40, WHITE, T("RANK %d   %06d", "PUESTO %d   %06d"),
                 rank_of(g.score) + 1, g.score);
    for (int i = 0; i < 3; i++) {
        int x = 136 + i * 20;
        if (i < g.name_len)
            print(x, 56, YELLOW, "%c", g.name[i]);
        gpu_rect(x - 2, 66, 12, 2,
                 i == g.name_len && (g.blink & 16) ? YELLOW : i < g.name_len ? WHITE : DIM);
    }

    for (int k = 0; k < KEY_COLS * KEY_ROWS; k++) {
        int x = KEY_X + (k % KEY_COLS) * KEY_W, y = y0 + (k / KEY_COLS) * KEY_H;
        int off = g.name_len >= 3 && k != KEY_DEL && k != KEY_OK;
        uint32_t fg = off ? GREY : WHITE;

        gpu_rect(x + 2, y + 2, KEY_W - 4, KEY_H - 4,
                 g.pad_used && k == g.sel ? PANEL_S : off ? SKY : PANEL);
        if (k == KEY_SPACE)
            gpu_text(x + 8, y + 8, fg, "SP");
        else if (k == KEY_DEL)
            gpu_text(x + 8, y + 8, ORANGE, "<-");
        else if (k == KEY_OK)
            gpu_text(x + 8, y + 8, g.name_len ? GREEN : GREY, "OK");
        else
            print(x + 12, y + 8, fg, "%c", key_chars[k]);
    }
    gpu_text(16, screen_h - 20, WHITE, T("SHOOT THE LETTERS  A/B:DELETE",
                                         "DISPARA A LAS LETRAS A/B:BORRAR"));
}

static void draw_table(void)
{
    print_center(28, YELLOW, T("HIGH SCORES", "TOP 10"));
    gpu_text(64, 44, GREY, T("     NAME   SCORE  LEVEL", "     NOMBRE PUNTOS NIVEL"));
    for (int i = 0; i < SAVE_RECORDS; i++) {
        const record_t *r = &store.rec[i];
        uint32_t color = i == g.table_new ? ((g.blink & 16) ? GREEN : YELLOW)
                       : i == 0 ? YELLOW : i < 3 ? CYAN : WHITE;
        print(64, 58 + i * 12, color, "%2d.  %c%c%c    %06u  %2d", i + 1,
              r->name[0], r->name[1], r->name[2], r->score, r->level);
    }
    draw_buttons();
    if (!g.table_from_game)
        gpu_text(16, screen_h - 20, WHITE, T("A:MENU", "A:MENU"));
}

void game_draw(int calibrated, int gun_present)
{
    gpu_clear(SKY);
    switch (g.state) {
    case GS_MENU:  draw_menu();             break;
    case GS_INTRO: draw_intro();            break;
    case GS_PLAY:  draw_play();             break;
    case GS_PAUSE: draw_pause(gun_present); break;
    case GS_CLEAR: draw_clear();            break;
    case GS_FAIL:  draw_fail();             break;
    case GS_OVER:  draw_over();             break;
    case GS_ENTRY: draw_entry();            break;
    default:       draw_table();            break;
    }

    if (g.state == GS_MENU) {
        if (!calibrated && !g.card_msg_t)
            print_center(188, GREY, T("TIP: CALIBRATE THE GUN FIRST", "CONSEJO: CALIBRA ANTES"));
        gpu_text(16, screen_h - 20, WHITE, T("A:SCREEN", "A:PANTALLA"));
    }
    if (g.card_msg_t) {
        int y = g.state == GS_TABLE ? 200 : g.state == GS_PAUSE ? 180 : 182;
        print_center(y, g.card_result == CARD_OK ? GREEN : ORANGE, card_text(), g.card_slot);
    }

    if (g.op) {
        gpu_rect(32, 92, 256, 56, WHITE);
        gpu_rect(34, 94, 252, 52, BLACK);
        print_center(108, YELLOW, T("ACCESSING MEMORY CARD", "ACCEDIENDO A MEMORY CARD"));
        print_center(126, WHITE, T("DO NOT REMOVE IT", "NO LA RETIRES"));
    }
    if (!gun_present)
        print_center(screen_h - 40, RED, T("CONNECT THE GUN", "CONECTA LA PISTOLA"));
}
