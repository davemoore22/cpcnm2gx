#include "lib/hardware.h"

void hardware_init(void) {

	/* Disable the CPC firmware */
	cpct_disableFirmware();

	/* Configure Mode 1 */
	cpct_setVideoMode(1);

	/* Standard 320x200 display */
	cpct_waitVSYNCStart();

	cpct_setCRTCReg(1, 40);
	cpct_setCRTCReg(2, 46);
	cpct_setCRTCReg(6, 25);
	cpct_setCRTCReg(7, 30);
	cpct_setCRTCReg(9, 7);

	/* Screen memory at 0xC000 */
	cpct_setCRTCReg(12, 0x30);
	cpct_setCRTCReg(13, 0x00);

	/* Clear screen memory */
	cpct_memset((void *)0xC000u, 0, 0x4000);

	/* Unlock and page in the Plus ASIC */
	cpct_asicUnlock();
	cpct_asicPageConnect();

	/* Disable existing Plus display features */
	ASIC_PRI = 0;
	ASIC_SPLT = 0;
	ASIC_SSCR = 0;

	/* Initially establish a black palette */
	for (u8 pen = 0; pen < 16; ++pen)
		cpct_asicSetPalColour(pen, 0);

	cpct_asicSetBorder(0);
}