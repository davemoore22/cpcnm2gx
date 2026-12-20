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
}
