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
