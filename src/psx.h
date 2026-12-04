/* Registros de la PlayStation usados por el test (ver psx-spx). */
#ifndef PSX_H
#define PSX_H

#include <stdint.h>

#define MMIO8(a)  (*(volatile uint8_t  *)(a))
#define MMIO16(a) (*(volatile uint16_t *)(a))
#define MMIO32(a) (*(volatile uint32_t *)(a))

/* SIO0: mandos y tarjetas de memoria */
#define JOY_DATA    MMIO8 (0x1F801040)
#define JOY_STAT    MMIO16(0x1F801044)
#define JOY_MODE    MMIO16(0x1F801048)
#define JOY_CTRL    MMIO16(0x1F80104A)
#define JOY_BAUD    MMIO16(0x1F80104E)

#define I_STAT      MMIO32(0x1F801070)
#define I_MASK      MMIO32(0x1F801074)

#define TIM2_CNT    MMIO16(0x1F801120)
#define TIM2_MODE   MMIO16(0x1F801124)

#define GPU_GP0     MMIO32(0x1F801810)
#define GPU_GP1     MMIO32(0x1F801814)
#define GPU_STAT    MMIO32(0x1F801814)

/* SPU: registros de voz (16 bytes por voz) y de control */
#define SPU_VOICE(v, r) MMIO16(0x1F801C00 + (v) * 16 + (r) * 2)
#define SPU_MVOL_L  MMIO16(0x1F801D80)
#define SPU_MVOL_R  MMIO16(0x1F801D82)
#define SPU_RVOL_L  MMIO16(0x1F801D84)
#define SPU_RVOL_R  MMIO16(0x1F801D86)
#define SPU_KON_LO  MMIO16(0x1F801D88)
#define SPU_KOFF_LO MMIO16(0x1F801D8C)
#define SPU_KOFF_HI MMIO16(0x1F801D8E)
#define SPU_PMON_LO MMIO16(0x1F801D90)
#define SPU_PMON_HI MMIO16(0x1F801D92)
#define SPU_NON_LO  MMIO16(0x1F801D94)
#define SPU_NON_HI  MMIO16(0x1F801D96)
#define SPU_EON_LO  MMIO16(0x1F801D98)
#define SPU_EON_HI  MMIO16(0x1F801D9A)
#define SPU_RBASE   MMIO16(0x1F801DA2)
#define SPU_TADDR   MMIO16(0x1F801DA6)
#define SPU_CNT     MMIO16(0x1F801DAA)
#define SPU_TCTRL   MMIO16(0x1F801DAC)
#define SPU_STAT    (*(volatile uint16_t *)0x1F801DAE)
#define SPU_CDVOL_L MMIO16(0x1F801DB0)
#define SPU_CDVOL_R MMIO16(0x1F801DB2)
#define SPU_EXVOL_L MMIO16(0x1F801DB4)
#define SPU_EXVOL_R MMIO16(0x1F801DB6)
#define SPU_DELAY   MMIO32(0x1F801014)

/* DMA4 (SPU) */
#define DMA4_MADR   MMIO32(0x1F8010C0)
#define DMA4_BCR    MMIO32(0x1F8010C4)
#define DMA4_CHCR   MMIO32(0x1F8010C8)
#define DMA_PCR     MMIO32(0x1F8010F0)

/* Letra de region de la BIOS ('E' = europea) */
#define BIOS_REGION (*(volatile const char *)0xBFC7FF52)

/* Timer 2 a reloj del sistema / 8 = 4.2336 MHz */
#define TICKS_PER_MS 4234u

static inline uint16_t ticks(void) { return TIM2_CNT; }

static inline uint32_t ticks_to_us(uint16_t t) { return (uint32_t)t * 1000u / TICKS_PER_MS; }

static inline void delay_us(uint32_t us)            /* us < 15000 */
{
    uint16_t start = ticks();
    uint16_t n     = (uint16_t)(us * TICKS_PER_MS / 1000u);
    while ((uint16_t)(ticks() - start) < n) {}
}

#endif
