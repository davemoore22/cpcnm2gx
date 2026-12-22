#include "lib/hardware.h"

void hardware_init(void) {

	/* Disable the CPC firmware. */
	cpct_disableFirmware();
}

void hardware_asic_init(void) {

	/* Unlock and page in the Plus ASIC. */
	cpct_asicUnlock();
	cpct_asicPageConnect();

	/* Start from a known ASIC display state. */
	ASIC_PRI = 0;
	ASIC_SPLT = 0;
	ASIC_SSCR = 0;

	/* MAG=0 disables each slot; never modify underlying physical RAM
	 * before the ASIC has been paged in (the fixed guards use it).
	 */
	for (u8 i = 0; i < ASIC_SPRITE_COUNT; ++i)
		ASIC_SPRITE_ATTR[i * ASIC_SPRITE_ATTR_STRIDE + ASIC_SPRITE_MAG_OFFSET] = 0;
}

#ifdef __SDCC
/* SDCC Z80 register calling convention: HL = ASIC row, DE = source,
 * one callee-cleaned mask byte on the stack. Keep interrupts enabled. */
void hardware_mask_sprite_row(volatile u8 *dst, const u8 *src, u8 mask) __naked {
	(void)dst;
	(void)src;
	(void)mask;
	__asm
		pop bc
		dec sp
		pop af
		push bc
		ld c, a
		ld b, #8
	 nm2gx_pair:
		srl c
		jr c, nm2gx_hidden_pair
		ld a, (de)
		ld (hl), a
		inc hl
		inc de
		ld a, (de)
		jr nm2gx_pair_end
	 nm2gx_hidden_pair:
		xor a
		ld (hl), a
		inc hl
		inc de
	 nm2gx_pair_end:
		ld (hl), a
		inc hl
		inc de
		djnz nm2gx_pair
		ret
	__endasm;
}
#else
/* Four pair-keep values per mask nibble; two table lookups mask
 * a complete row. No scratch buffer or eight per-pair branches.
 */
static const u8 g_keep_pair[16][4] = {
	{0xFFu, 0xFFu, 0xFFu, 0xFFu},
	{0x00u, 0xFFu, 0xFFu, 0xFFu},
	{0xFFu, 0x00u, 0xFFu, 0xFFu},
	{0x00u, 0x00u, 0xFFu, 0xFFu},
	{0xFFu, 0xFFu, 0x00u, 0xFFu},
	{0x00u, 0xFFu, 0x00u, 0xFFu},
	{0xFFu, 0x00u, 0x00u, 0xFFu},
	{0x00u, 0x00u, 0x00u, 0xFFu},
	{0xFFu, 0xFFu, 0xFFu, 0x00u},
	{0x00u, 0xFFu, 0xFFu, 0x00u},
	{0xFFu, 0x00u, 0xFFu, 0x00u},
	{0x00u, 0x00u, 0xFFu, 0x00u},
	{0xFFu, 0xFFu, 0x00u, 0x00u},
	{0x00u, 0xFFu, 0x00u, 0x00u},
	{0xFFu, 0x00u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x00u},
};

void hardware_mask_sprite_row(volatile u8 *dst, const u8 *src, u8 mask) {

	const u8 *lo = g_keep_pair[mask & 15u];
	const u8 *hi = g_keep_pair[mask >> 4];

	/* Unrolled byte writes; each pair uses the same keep value.
	 * Destination is the actual mapped ASIC sprite pattern RAM.
	 */
	dst[0] = src[0] & lo[0];
	dst[1] = src[1] & lo[0];
	dst[2] = src[2] & lo[1];
	dst[3] = src[3] & lo[1];
	dst[4] = src[4] & lo[2];
	dst[5] = src[5] & lo[2];
	dst[6] = src[6] & lo[3];
	dst[7] = src[7] & lo[3];
	dst[8] = src[8] & hi[0];
	dst[9] = src[9] & hi[0];
	dst[10] = src[10] & hi[1];
	dst[11] = src[11] & hi[1];
	dst[12] = src[12] & hi[2];
	dst[13] = src[13] & hi[2];
	dst[14] = src[14] & hi[3];
	dst[15] = src[15] & hi[3];
}
#endif
