/*
 * Memory Card por SIO0 a mano (sin BIOS) y formato de ficheros (ver psx-spx).
 *
 * Reglas para no estropear partidas de otros juegos:
 *  - nunca se formatea;
 *  - si el directorio tiene errores no se escribe nada;
 *  - solo se escribe en nuestro bloque, o en uno libre si aun no lo tenemos,
 *    y en la unica entrada de directorio de ese bloque;
 *  - en un fichero nuevo la entrada de directorio se escribe al final.
 */
#include "psx.h"
#include "card.h"

#define FRAME          128
#define BLOCKS         15
#define BLOCK_FRAMES   64
#define RETRIES        3

#define CTRL_SELECT    0x1003        /* TXEN | /JOYn | IRQ por /ACK */
#define CTRL_PORT2     0x2000
#define CTRL_ACK       0x0010
#define STAT_TXRDY     0x0001
#define STAT_RXNE      0x0002
#define STAT_ACKLOW    0x0080
#define IRQ_SIO0       (1u << 7)

#define TIMEOUT_TICKS  (12u * TICKS_PER_MS)   /* las tarjetas tardan mas */

#define ST_FIRST       0x51
#define ST_FREE        0xA0

/* Producto inventado: no coincide con ningun juego comercial */
static const char FILE_NAME[] = "BASLUS-99945GCON45";
static const char FILE_TITLE[] = "GCON45 TEST";

#define SAVE_VERSION   1
#define DATA_FRAME_A   2             /* dos copias de los datos */
#define DATA_FRAME_B   3

/* --------------------------------------------------------------- bus SIO */

static int wait_stat(uint16_t mask)
{
    uint16_t start = ticks();
    while (!(JOY_STAT & mask))
        if ((uint16_t)(ticks() - start) > TIMEOUT_TICKS)
            return 0;
    return 1;
}

static uint16_t sio_ctrl;

static void sio_open(int port)
{
    sio_ctrl = CTRL_SELECT | (port ? CTRL_PORT2 : 0);
    JOY_CTRL = sio_ctrl;
    do
        (void)JOY_DATA;
    while (JOY_STAT & STAT_RXNE);
    delay_us(40);
}

static void sio_close(void)
{
    delay_us(20);
    JOY_CTRL = 0;
    delay_us(200);
}

/* Envia un byte y devuelve el recibido, o -1. El ultimo no lleva /ACK. */
static int sio_xfer(uint8_t tx, int last)
{
    JOY_CTRL = sio_ctrl | CTRL_ACK;
    I_STAT = ~IRQ_SIO0;

    if (!wait_stat(STAT_TXRDY))
        return -1;
    JOY_DATA = tx;
    if (!wait_stat(STAT_RXNE))
        return -1;
    int rx = JOY_DATA;
    if (last)
        return rx;

    uint16_t start = ticks();
    while (!(I_STAT & IRQ_SIO0))
        if ((uint16_t)(ticks() - start) > TIMEOUT_TICKS)
            return -1;
    start = ticks();
    while (JOY_STAT & STAT_ACKLOW)
        if ((uint16_t)(ticks() - start) > TIMEOUT_TICKS)
            return -1;
    return rx;
}

/* Envia 'cmd' y la cabecera comun. 1 = la tarjeta respondio 5A 5D. */
static int sio_command(uint8_t cmd, int sector)
{
    if (sio_xfer(0x81, 0) < 0)
        return 0;
    if (sio_xfer(cmd, 0) < 0)                    /* FLAG */
        return 0;
    int id1 = sio_xfer(0x00, 0);
    int id2 = sio_xfer(0x00, 0);
    if (id1 != 0x5A || id2 != 0x5D)
        return 0;
    return sio_xfer((uint8_t)(sector >> 8), 0) >= 0 &&
           sio_xfer((uint8_t)sector, 0) >= 0;
}

static int read_once(int port, int sector, uint8_t *buf)
{
    int ok = 0;

    sio_open(port);
    if (sio_command('R', sector)) {
        int ack1 = sio_xfer(0, 0), ack2 = sio_xfer(0, 0);
        int hi = sio_xfer(0, 0), lo = sio_xfer(0, 0);

        if (ack1 == 0x5C && ack2 == 0x5D && hi == (sector >> 8) && lo == (sector & 0xFF)) {
            uint8_t sum = (uint8_t)(hi ^ lo);
            int i;
            for (i = 0; i < FRAME; i++) {
                int b = sio_xfer(0, 0);
                if (b < 0)
                    break;
                buf[i] = (uint8_t)b;
                sum ^= (uint8_t)b;
            }
            if (i == FRAME) {
                int chk = sio_xfer(0, 0);
                int end = sio_xfer(0, 1);
                ok = chk == sum && end == 'G';
            }
        }
    }
    sio_close();
    return ok;
}

static int write_once(int port, int sector, const uint8_t *buf)
{
    int ok = 0;

    sio_open(port);
    if (sio_command('W', sector)) {
        uint8_t sum = (uint8_t)((sector >> 8) ^ sector);
        int i;
        for (i = 0; i < FRAME; i++) {
            if (sio_xfer(buf[i], 0) < 0)
                break;
            sum ^= buf[i];
        }
        if (i == FRAME && sio_xfer(sum, 0) >= 0) {
            int ack1 = sio_xfer(0, 0), ack2 = sio_xfer(0, 0);
            int end = sio_xfer(0, 1);
            ok = ack1 == 0x5C && ack2 == 0x5D && end == 'G';
        }
    }
    sio_close();
    return ok;
}

static void pause_ms(int ms)
{
    while (ms--)
        delay_us(1000);
}

static int read_frame(int port, int sector, uint8_t *buf)
{
    for (int t = 0; t < RETRIES; t++) {
        if (read_once(port, sector, buf))
            return 1;
        pause_ms(5);
    }
    return 0;
}

/* Escribe y comprueba releyendo */
static int write_frame(int port, int sector, const uint8_t *buf)
{
    static uint8_t check[FRAME];

    for (int t = 0; t < RETRIES; t++) {
        int ok = write_once(port, sector, buf);
        pause_ms(20);                            /* grabacion de la flash */
        if (ok && read_frame(port, sector, check)) {
            int i = 0;
            while (i < FRAME && check[i] == buf[i])
                i++;
            if (i == FRAME)
                return 1;
        }
    }
    return 0;
}

/* ------------------------------------------------------------ ficheros */

typedef struct {
    uint8_t state[BLOCKS];
    uint8_t good[BLOCKS];            /* entrada con checksum correcto */
    int     bad_entries;
    int     ours;                    /* bloque 1..15 de nuestro fichero, 0 = no */
    int     ours_wrong_size;
} card_dir_t;

static uint8_t xor_sum(const uint8_t *buf)
{
    uint8_t x = 0;
    for (int i = 0; i < FRAME - 1; i++)
        x ^= buf[i];
    return x;
}

static int same_name(const uint8_t *entry)
{
    for (int i = 0;; i++) {
        if (entry[10 + i] != (uint8_t)FILE_NAME[i])
            return 0;
        if (!FILE_NAME[i])
            return 1;
    }
}

static int mount(int port, card_dir_t *d)
{
    static uint8_t buf[FRAME];

    if (!read_frame(port, 0, buf))
        return CARD_NONE;
    if (buf[0] != 'M' || buf[1] != 'C' || buf[FRAME - 1] != xor_sum(buf))
        return CARD_UNFORMATTED;

    d->ours = 0;
    d->bad_entries = 0;
    d->ours_wrong_size = 0;
    for (int b = 1; b <= BLOCKS; b++) {
        if (!read_frame(port, b, buf))
            return CARD_ERROR;
        d->good[b - 1] = buf[FRAME - 1] == xor_sum(buf);
        d->state[b - 1] = buf[0];
        if (!d->good[b - 1]) {
            d->bad_entries++;
            continue;
        }
        if (buf[0] == ST_FIRST && !d->ours && same_name(buf)) {
            uint32_t size = (uint32_t)buf[4] | ((uint32_t)buf[5] << 8) |
                            ((uint32_t)buf[6] << 16) | ((uint32_t)buf[7] << 24);
            d->ours = b;
            d->ours_wrong_size = size != BLOCK_FRAMES * FRAME;
        }
    }
    return CARD_OK;
}

/* Bloque libre sin sectores defectuosos; 0 = ninguno, -1 = error */
static int free_block(int port, const card_dir_t *d)
{
    static uint8_t buf[FRAME];
    uint16_t broken = 0;             /* bit b = el bloque b tiene un sector malo */

    for (int i = 0; i < 20; i++) {
        if (!read_frame(port, 16 + i, buf))
            return -1;
        uint32_t sector = (uint32_t)buf[0] | ((uint32_t)buf[1] << 8) |
                          ((uint32_t)buf[2] << 16) | ((uint32_t)buf[3] << 24);
        if (sector < 16 * BLOCK_FRAMES)
            broken |= (uint16_t)(1u << (sector / BLOCK_FRAMES));
    }
    /* primero los nunca usados; despues los de ficheros borrados */
    for (int pass = 0; pass < 2; pass++)
        for (int b = 1; b <= BLOCKS; b++) {
            uint8_t st = d->state[b - 1];
            int is_free = pass == 0 ? st == ST_FREE : (st >= 0xA1 && st <= 0xA3);
            if (d->good[b - 1] && is_free && !(broken & (1u << b)))
                return b;
        }
    return 0;
}

/* ------------------------------------------------------------- partida */

static void clear(uint8_t *buf)
{
    for (int i = 0; i < FRAME; i++)
        buf[i] = 0;
}

static void put16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void put32(uint8_t *p, uint32_t v) { put16(p, (uint16_t)v); put16(p + 2, (uint16_t)(v >> 16)); }
static uint16_t get16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t get32(const uint8_t *p) { return get16(p) | ((uint32_t)get16(p + 2) << 16); }

static uint32_t data_hash(const uint8_t *buf)    /* FNV-1a de los 124 primeros */
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < FRAME - 4; i++)
        h = (h ^ buf[i]) * 16777619u;
    return h;
}

static void pack(const save_t *s, uint16_t seq, uint8_t *buf)
{
    clear(buf);
    buf[0] = 'G'; buf[1] = 'C'; buf[2] = '4'; buf[3] = '5';
    put16(buf + 4, SAVE_VERSION);
    put16(buf + 6, seq);
    buf[8]  = s->cont_valid;
    buf[9]  = s->cont_level;
    buf[10] = s->cont_lives;
    buf[11] = s->cont_combo;
    put32(buf + 12, s->cont_score);
    put32(buf + 16, s->cont_id);
    put16(buf + 20, s->cont_shots);
    put16(buf + 22, s->cont_hits);
    for (int i = 0; i < SAVE_RECORDS; i++) {
        uint8_t *r = buf + 24 + i * 8;
        put32(r, s->rec[i].score);
        for (int c = 0; c < 3; c++)
            r[4 + c] = (uint8_t)s->rec[i].name[c];
        r[7] = s->rec[i].level;
    }
    put32(buf + FRAME - 4, data_hash(buf));
}

/* CARD_OK, CARD_NEWER o CARD_BAD_SAVE */
static int unpack(const uint8_t *buf, save_t *s, uint16_t *seq)
{
    if (buf[0] != 'G' || buf[1] != 'C' || buf[2] != '4' || buf[3] != '5' ||
        get32(buf + FRAME - 4) != data_hash(buf))
        return CARD_BAD_SAVE;
    if (get16(buf + 4) > SAVE_VERSION)
        return CARD_NEWER;

    *seq = get16(buf + 6);
    s->cont_valid = buf[8] == 1;
    s->cont_level = buf[9];
    s->cont_lives = buf[10];
    s->cont_combo = buf[11];
    s->cont_score = get32(buf + 12);
    s->cont_id    = get32(buf + 16);
    s->cont_shots = get16(buf + 20);
    s->cont_hits  = get16(buf + 22);
    if (s->cont_valid && (s->cont_level < 1 || s->cont_level > 30 ||
                          s->cont_lives < 1 || s->cont_lives > 5))
        s->cont_valid = 0;
    for (int i = 0; i < SAVE_RECORDS; i++) {
        const uint8_t *r = buf + 24 + i * 8;
        s->rec[i].score = get32(r);
        for (int c = 0; c < 3; c++)
            s->rec[i].name[c] = (r[4 + c] >= ' ' && r[4 + c] <= 'Z') ? (char)r[4 + c] : '.';
        s->rec[i].level = r[7];
    }
    return CARD_OK;
}

/* Lee las dos copias y se queda con la mas reciente que sea valida */
static int read_save(int port, int block, save_t *s, uint16_t *seq)
{
    static uint8_t buf[FRAME];
    static save_t tmp;
    int result = CARD_BAD_SAVE, io_error = 0;

    for (int f = DATA_FRAME_A; f <= DATA_FRAME_B; f++) {
        uint16_t n = 0;
        if (!read_frame(port, block * BLOCK_FRAMES + f, buf)) {
            io_error = 1;
            continue;
        }
        int r = unpack(buf, &tmp, &n);
        if (r == CARD_NEWER)
            return r;
        if (r == CARD_OK && (result != CARD_OK || (int16_t)(n - *seq) > 0)) {
            *s = tmp;
            *seq = n;
            result = CARD_OK;
        }
    }
    return (result != CARD_OK && io_error) ? CARD_ERROR : result;
}

/* Cabecera del fichero: titulo en Shift-JIS de ancho completo y paleta */
static void title_frame(uint8_t *buf)
{
    static const uint16_t palette[4] = { 0x0000, 0x001F, 0x7FFF, 0x03FF };

    clear(buf);
    buf[0] = 'S';
    buf[1] = 'C';
    buf[2] = 0x11;                   /* un fotograma de icono */
    buf[3] = 1;                      /* ocupa un bloque */
    for (int i = 0; FILE_TITLE[i]; i++) {
        char c = FILE_TITLE[i];
        uint16_t sj = (c >= 'A' && c <= 'Z') ? 0x8260 + (c - 'A')
                    : (c >= '0' && c <= '9') ? 0x824F + (c - '0') : 0x8140;
        buf[4 + i * 2] = (uint8_t)(sj >> 8);
        buf[5 + i * 2] = (uint8_t)sj;
    }
    for (int i = 0; i < 4; i++)
        put16(buf + 96 + i * 2, palette[i]);
}

/* Icono 16x16: una diana */
static void icon_frame(uint8_t *buf)
{
    clear(buf);
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            int dx = 2 * x - 15, dy = 2 * y - 15, d = dx * dx + dy * dy;
            int c = d <= 12 ? 3 : d <= 50 ? 1 : d <= 130 ? 2 : d <= 240 ? 1 : 0;
            buf[y * 8 + x / 2] |= (uint8_t)(c << ((x & 1) * 4));
        }
}

static void dir_entry(uint8_t *buf)
{
    clear(buf);
    buf[0] = ST_FIRST;
    put32(buf + 4, BLOCK_FRAMES * FRAME);
    put16(buf + 8, 0xFFFF);          /* unico bloque */
    for (int i = 0; FILE_NAME[i]; i++)
        buf[10 + i] = (uint8_t)FILE_NAME[i];
    buf[FRAME - 1] = xor_sum(buf);
}

/* Cuanto mas informativo es un fallo, mas alto */
static int worse(int a, int b)
{
    static const uint8_t rank[] = {
        [CARD_OK] = 9, [CARD_NEWER] = 8, [CARD_BAD_SAVE] = 7, [CARD_ERROR] = 6,
        [CARD_BAD_DIR] = 5, [CARD_FULL] = 4, [CARD_NO_SAVE] = 3,
        [CARD_UNFORMATTED] = 2, [CARD_NONE] = 1
    };
    return rank[b] > rank[a] ? b : a;
}

int card_load(save_t *s, int *slot)
{
    static card_dir_t dir;
    int result = CARD_NONE;

    for (int port = 0; port < 2; port++) {
        int r = mount(port, &dir);
        if (r == CARD_OK) {
            if (dir.ours && !dir.ours_wrong_size) {
                uint16_t seq = 0;
                r = read_save(port, dir.ours, s, &seq);
                if (r == CARD_OK || r == CARD_NEWER) {
                    *slot = port + 1;
                    return r;
                }
            } else {
                r = dir.ours ? CARD_BAD_SAVE : dir.bad_entries ? CARD_BAD_DIR : CARD_NO_SAVE;
            }
        }
        result = worse(result, r);
    }
    return result;
}

int card_save(const save_t *s, int *slot)
{
    static card_dir_t dir;
    static save_t old;
    static uint8_t buf[FRAME];
    int port = -1, block = 0, is_new = 0;
    uint16_t seq = 0;
    int result = CARD_NONE;

    /* 1) la ranura que ya tiene nuestra partida */
    for (int p = 0; p < 2 && port < 0; p++) {
        int r = mount(p, &dir);
        if (r == CARD_OK && dir.ours) {
            if (dir.bad_entries)
                return CARD_BAD_DIR;
            if (dir.ours_wrong_size)
                return CARD_BAD_SAVE;
            r = read_save(p, dir.ours, &old, &seq);
            if (r == CARD_NEWER || r == CARD_ERROR)
                return r;
            port = p;
            block = dir.ours;
        } else if (r == CARD_ERROR) {
            return r;                /* podria estar ahi: no crear otra */
        }
    }
    /* 2) si no, la primera tarjeta formateada con un bloque libre */
    for (int p = 0; p < 2 && port < 0; p++) {
        int r = mount(p, &dir);
        if (r == CARD_OK) {
            if (dir.bad_entries) {
                r = CARD_BAD_DIR;
            } else {
                int b = free_block(p, &dir);
                if (b > 0) {
                    port = p;
                    block = b;
                    is_new = 1;
                } else {
                    r = b < 0 ? CARD_ERROR : CARD_FULL;
                }
            }
        }
        result = worse(result, r);
    }
    if (port < 0)
        return result;

    int base = block * BLOCK_FRAMES;
    seq++;

    if (is_new) {
        title_frame(buf);
        if (!write_frame(port, base, buf))
            return CARD_ERROR;
        icon_frame(buf);
        if (!write_frame(port, base + 1, buf))
            return CARD_ERROR;
    }
    pack(s, seq, buf);
    if (!write_frame(port, base + DATA_FRAME_A, buf) ||
        !write_frame(port, base + DATA_FRAME_B, buf))
        return CARD_ERROR;
    if (is_new) {
        dir_entry(buf);
        if (!write_frame(port, block, buf))
            return CARD_ERROR;
    }
    *slot = port + 1;
    return CARD_OK;
}
