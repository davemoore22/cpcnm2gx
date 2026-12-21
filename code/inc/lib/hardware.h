#pragma once

/* System Includes */
#include <cpctelera.h>

/* ASIC Registers */
#define ASIC_PRI (*(volatile u8 *)0x6800u)
#define ASIC_SPLT (*(volatile u8 *)0x6801u)
#define ASIC_SSA_HI (*(volatile u8 *)0x6802u)
#define ASIC_SSA_LO (*(volatile u8 *)0x6803u)
#define ASIC_SSCR (*(volatile u8 *)0x6804u)

/* Plus DMA channel 2 and interrupt control. */
#define ASIC_IVR (*(volatile u8 *)0x6805u)
#define ASIC_DMA2_SAR_LO (*(volatile u8 *)0x6C08u)
#define ASIC_DMA2_SAR_HI (*(volatile u8 *)0x6C09u)
#define ASIC_DMA2_PPR (*(volatile u8 *)0x6C0Au)
#define ASIC_DCSR (*(volatile u8 *)0x6C0Fu)

#define ASIC_DMA2_ENABLE 0x04u
#define ASIC_DMA2_IRQ 0x10u
#define ASIC_DMA_OTHER_ENABLES 0x03u

#define ASIC_PEN0 (*(volatile u16 *)0x6400u)
#define ASIC_PEN3 (*(volatile u16 *)0x6406u)

/* Plus hardware sprites. Pattern RAM is byte-per-pixel; sprite inks
 * are shared and index zero is transparent. Attribute stride is 8.
 */
#define ASIC_SPRITE_PATTERN ((volatile u8 *)0x4000u)
#define ASIC_SPRITE_ATTR ((volatile u8 *)0x6000u)
#define ASIC_SPRITE_PALETTE ((volatile u16 *)0x6422u)
#define ASIC_SPRITE_COUNT 16u
#define ASIC_SPRITE_ATTR_STRIDE 8u
#define ASIC_SPRITE_MAG_OFFSET 4u

/* Public Functions */
void hardware_init(void);

/* Unlock, map and reset the ASIC after initial screen setup.
 * The ASIC remains mapped (0x4000-0x7FFF). */
void hardware_asic_init(void);

/* Copy one 16-pixel sprite row, clearing the pairs selected by mask.
 * Bit 0 selects the leftmost pair. Source and destination are distinct. */
void hardware_mask_sprite_row(volatile u8 *dst, const u8 *src, u8 mask);
