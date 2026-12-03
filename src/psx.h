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

#define SPU_MVOL_L  MMIO16(0x1F801D80)
#define SPU_MVOL_R  MMIO16(0x1F801D82)
#define SPU_KOFF_LO MMIO16(0x1F801D8C)
#define SPU_KOFF_HI MMIO16(0x1F801D8E)
#define SPU_CNT     MMIO16(0x1F801DAA)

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
