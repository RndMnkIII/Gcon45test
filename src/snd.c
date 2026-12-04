/*
 * Efectos de sonido por la SPU (ver psx-spx). Las muestras se copian una vez
 * a la RAM de sonido por DMA4 y cada efecto tiene su propia voz.
 * Todas las esperas tienen limite: un core o emulador raro no cuelga el test.
 */
#include "psx.h"
#include "snd.h"
#include "sfx_data.h"

#define SPU_RAM_BASE  0x1010          /* 0000h-0FFFh son buffers de captura */
#define MODE_MASK     0x0030
#define MODE_DMA_WR   0x0020
#define TIMEOUT_MS    50u

static int ready;

/* 0 si vence el plazo. 'since' acumula el tiempo (TIM2 es de 16 bits). */
static int in_time(uint32_t *since, uint16_t *last)
{
    uint16_t now = ticks();

    *since += (uint16_t)(now - *last);
    *last = now;
    return *since <= TIMEOUT_MS * TICKS_PER_MS;
}

static int wait_spu(uint16_t mask, uint16_t value)
{
    uint32_t elapsed = 0;
    uint16_t last = ticks();

    while ((SPU_STAT & mask) != value)
        if (!in_time(&elapsed, &last))
            return 0;
    return 1;
}

static int wait_dma(void)
{
    uint32_t elapsed = 0;
    uint16_t last = ticks();

    while (DMA4_CHCR & (1u << 24))
        if (!in_time(&elapsed, &last))
            return 0;
    return 1;
}

static int upload(void)
{
    SPU_CNT = 0xC000;
    if (!wait_spu(MODE_MASK, 0))
        return 0;
    SPU_TCTRL = 0x0004;
    SPU_TADDR = SPU_RAM_BASE >> 3;
    SPU_CNT = 0xC000 | MODE_DMA_WR;
    if (!wait_spu(MODE_MASK, MODE_DMA_WR))
        return 0;

    DMA4_MADR = (uint32_t)sfx_bank;
    DMA4_BCR  = 0x10 | ((uint32_t)(SFX_BANK_WORDS / 16) << 16);
    DMA4_CHCR = 0x01000201;

    int ok = wait_dma() && wait_spu(0x0400, 0);       /* DMA y SPU libres */
    SPU_CNT = 0xC000;
    return ok;
}

int snd_init(void)
{
    SPU_DELAY = 0x200931E1;           /* temporizacion que deja la BIOS */
    DMA_PCR |= 0x000B0000;            /* activar DMA4 */

    SPU_CNT = 0;
    SPU_MVOL_L = 0;
    SPU_MVOL_R = 0;
    SPU_KOFF_LO = 0xFFFF;
    SPU_KOFF_HI = 0x00FF;
    for (int v = 0; v < 24; v++) {
        SPU_VOICE(v, 0) = 0;
        SPU_VOICE(v, 1) = 0;
    }
    SPU_PMON_LO = SPU_PMON_HI = 0;
    SPU_NON_LO  = SPU_NON_HI  = 0;
    SPU_EON_LO  = SPU_EON_HI  = 0;
    SPU_RVOL_L = SPU_RVOL_R = 0;      /* sin reverberacion */
    SPU_CDVOL_L = SPU_CDVOL_R = 0;
    SPU_EXVOL_L = SPU_EXVOL_R = 0;
    SPU_RBASE = 0xFFFE;

    ready = upload();
    if (ready) {
        SPU_MVOL_L = 0x3FFF;
        SPU_MVOL_R = 0x3FFF;
    }
    return ready;
}

void snd_play(int sfx)
{
    if (!ready)
        return;

    int v = sfx;                      /* una voz por efecto */
    uint16_t vol = (sfx == SFX_SHOT) ? 0x3FFF : 0x2C00;

    SPU_VOICE(v, 0) = vol;
    SPU_VOICE(v, 1) = vol;
    SPU_VOICE(v, 2) = SFX_PITCH;
    SPU_VOICE(v, 3) = (uint16_t)((SPU_RAM_BASE + sfx_offset[sfx]) >> 3);
    SPU_VOICE(v, 4) = 0x000F;         /* ataque inmediato, sustain al maximo */
    SPU_VOICE(v, 5) = 0x0000;
    SPU_KON_LO = (uint16_t)(1u << v);
}
