#include "lib/raster.h"
#include "lib/hardware.h"

/* Raster Positions */
#define RASTER_TOP_END 8u
#define RASTER_HUD 168u
#define RASTER_END 202u

/* Raster Phases */
#define RASTER_PHASE_PLAYFIELD 0u
#define RASTER_PHASE_HUD 1u
#define RASTER_PHASE_END 2u

/* Raster Colours */
#define COLOUR_FRAME cpctm_asicColor(11, 9, 6)
#define COLOUR_PLAYFIELD cpctm_asicColor(2, 3, 4)
#define COLOUR_HUD cpctm_asicColor(5, 4, 6)

/* Private State */
static volatile u8 g_raster_phase;
static volatile u8 g_raster_frame;

/* Private Functions */

static void raster_interrupt(void) {

	switch (g_raster_phase) {

	case RASTER_PHASE_PLAYFIELD:

		ASIC_PRI = RASTER_HUD;

		g_raster_phase = RASTER_PHASE_HUD;

		ASIC_PEN0 = COLOUR_PLAYFIELD;

		break;

	case RASTER_PHASE_HUD:

		ASIC_PEN0 = COLOUR_HUD;
		ASIC_PRI = RASTER_END;

		g_raster_phase = RASTER_PHASE_END;

		break;

	case RASTER_PHASE_END:

	default:

		ASIC_PEN0 = COLOUR_FRAME;
		ASIC_PRI = RASTER_TOP_END;

		g_raster_phase = RASTER_PHASE_PLAYFIELD;

		++g_raster_frame;

		break;
	}
}

/* Public Functions */

void raster_init(void) {

	g_raster_phase = RASTER_PHASE_PLAYFIELD;
	g_raster_frame = 0;

	cpct_waitVSYNCStart();

	ASIC_PEN0 = COLOUR_FRAME;
	ASIC_PRI = RASTER_TOP_END;

	cpct_setInterruptHandler(raster_interrupt);
}

u8 raster_get_frame(void) {

	return g_raster_frame;
}

u8 raster_wait_frame(u8 previous) {

	u8 current;

	do {
		current = g_raster_frame;
	} while (current == previous);

	return current;
}