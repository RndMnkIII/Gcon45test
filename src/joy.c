/*
 * Sondeo de mandos por SIO0 a mano (sin BIOS), 250 kHz, comando 0x42.
 * Se guarda todo lo recibido y la latencia de /ACK para poder depurar
 * adaptadores y cores FPGA.
 */
#include "psx.h"
#include "joy.h"

#define CTRL_SELECT   0x1003   /* TXEN | /JOYn | IRQ por /ACK */
#define CTRL_PORT2    0x2000
#define CTRL_ACK      0x0010
#define STAT_TXRDY    0x0001
#define STAT_RXNE     0x0002
#define STAT_ACKLOW   0x0080
#define IRQ_SIO0      (1u << 7)

#define TIMEOUT_TICKS 900      /* ~210 us */

void joy_init(void)
{
    JOY_CTRL = 0x0040;         /* reset */
    JOY_MODE = 0x000D;         /* 8 bits, sin paridad, factor x1 */
    JOY_BAUD = 0x0088;         /* ~250 kHz */
    JOY_CTRL = 0;
}

static int wait_stat(uint16_t mask)
{
    uint16_t start = ticks();
    while (!(JOY_STAT & mask))
        if ((uint16_t)(ticks() - start) > TIMEOUT_TICKS)
            return 0;
    return 1;
}

void joy_poll(int port, joy_t *r)
{
    uint16_t ctrl = CTRL_SELECT | (port ? CTRL_PORT2 : 0);
    int total = JOY_MAX_BYTES;

    for (int i = 0; i < JOY_MAX_BYTES; i++)
        r->rx[i] = 0xFF;
    r->len = 0;
    r->acks = 0;
    r->ack_max_us = 0;

    JOY_CTRL = ctrl;
    /* Lectura de limpieza siempre, aunque el FIFO parezca vacio: algunos
     * emuladores (Mednafen) solo arman la recepcion tras leer JOY_DATA. */
    do
        (void)JOY_DATA;
    while (JOY_STAT & STAT_RXNE);
    delay_us(40);

    for (int i = 0; i < total; i++) {
        uint8_t tx = (i == 0) ? 0x01 : (i == 1) ? 0x42 : 0x00;

        JOY_CTRL = ctrl | CTRL_ACK;
        I_STAT = ~IRQ_SIO0;

        if (!wait_stat(STAT_TXRDY))
            break;
        JOY_DATA = tx;
        if (!wait_stat(STAT_RXNE))
            break;
        r->rx[i] = JOY_DATA;
        r->len = i + 1;

        if (i == 1) {                      /* ID bajo: longitud en halfwords */
            int hw = r->rx[1] & 0x0F;
            int n  = 3 + 2 * (hw ? hw : 16);
            if (r->rx[1] != 0xFF && n < total)
                total = n;
        }
        if (i == total - 1)
            break;                         /* el ultimo byte no lleva /ACK */

        uint16_t start = ticks();
        while (!(I_STAT & IRQ_SIO0))
            if ((uint16_t)(ticks() - start) > TIMEOUT_TICKS)
                goto done;
        uint32_t us = ticks_to_us((uint16_t)(ticks() - start));
        if (us > r->ack_max_us)
            r->ack_max_us = us;
        r->acks++;

        start = ticks();                   /* esperar a que /ACK suba */
        while (JOY_STAT & STAT_ACKLOW)
            if ((uint16_t)(ticks() - start) > TIMEOUT_TICKS)
                goto done;
    }

done:
    delay_us(20);
    JOY_CTRL = 0;
    delay_us(20);
}
