#include "mod/game.h"

#include "lib/hardware.h"
#include "lib/raster.h"
#include "lib/profile.h"

/* Initial Display Geometry */
#define RASTER_TOP_END 8u
#define RASTER_HUD 168u
#define RASTER_END 202u

/* Raster Colours */
#define COLOUR_FRAME cpctm_asicColor(11, 9, 6)
#define COLOUR_PLAYFIELD cpctm_asicColor(2, 3, 4)
#define COLOUR_HUD cpctm_asicColor(5, 4, 6)

/* Display-specific raster actions. */
static void raster_playfield(void) {

	ASIC_PEN0 = COLOUR_PLAYFIELD;
}

static void raster_hud(void) {

	ASIC_PEN0 = COLOUR_HUD;
}

static void raster_end(void) {

	ASIC_PEN0 = COLOUR_FRAME;
}

/* Events run in ascending scanline order and repeat every frame. */
static const raster_event_t g_game_rasters[] = {
	{RASTER_TOP_END, raster_playfield},
	{RASTER_HUD, raster_hud},
	{RASTER_END, raster_end}
};

void game_start(void) {

	hardware_init();

	ASIC_PEN0 = COLOUR_FRAME;

	if (!raster_init(g_game_rasters,
		(u8)(sizeof(g_game_rasters) / sizeof(g_game_rasters[0])))) {

		/* Invalid configuration: signal failure with a red border. */
		cpct_asicSetBorder(cpctm_asicColor(15, 0, 0));

		while (1) {}
	}

	u8 frame = raster_get_frame();

#if NM2GX_PROFILE
	profile_init(frame);
#endif

	while (1) {

		frame = raster_wait_frame(frame);

#if NM2GX_PROFILE
		profile_frame_begin(frame);
#endif

		/* Future game update */

		/* Future display update */

#if NM2GX_PROFILE_FORCE_OVERRUN
		/* Deliberately cross two frame boundaries once every 64 frames.
		 * Keep the original frame value so diagnostics see the delay. */
		if (!(frame & 63u)) {

			u8 delayed = raster_wait_frame(frame);
			(void)raster_wait_frame(delayed);
		}
#endif

#if NM2GX_PROFILE
		profile_frame_end(frame);
#endif
	}
}
