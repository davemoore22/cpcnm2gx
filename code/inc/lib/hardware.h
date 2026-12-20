#pragma once

/* System Includes */
#include <cpctelera.h>

/* ASIC Registers */
#define ASIC_PRI (*(volatile u8 *)0x6800u)
#define ASIC_SPLT (*(volatile u8 *)0x6801u)
#define ASIC_SSA_HI (*(volatile u8 *)0x6802u)
#define ASIC_SSA_LO (*(volatile u8 *)0x6803u)
#define ASIC_SSCR (*(volatile u8 *)0x6804u)

#define ASIC_PEN0 (*(volatile u16 *)0x6400u)

/* Public Functions */
void hardware_init(void);

/* Unlock, map and reset the ASIC after initial screen setup.
 * The ASIC remains mapped (0x4000-0x7FFF). */
void hardware_asic_init(void);
