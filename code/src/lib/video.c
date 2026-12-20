#include "lib/video.h"
#include "lib/hardware.h"
#include "lib/layout.h"
#include "lib/raster.h"

/* Initial Raster Positions */
#define RASTER_TOP_END VIDEO_FRAME_TOP_HEIGHT
#define RASTER_HUD VIDEO_FRAME_BOTTOM_Y /* Keep the tested PRI at 168. */
#define RASTER_END (VIDEO_SCREEN_HEIGHT + 2u)

/* Raster Colours */
#define COLOUR_FRAME cpctm_asicColor(2, 3, 4)
#define COLOUR_PLAYFIELD cpctm_asicColor(2, 3, 4)
#define COLOUR_HUD cpctm_asicColor(5, 4, 6)
#define COLOUR_SHADOW cpctm_asicColor(3, 4, 5)
#define COLOUR_METAL cpctm_asicColor(7, 7, 8)
#define COLOUR_HIGHLIGHT cpctm_asicColor(14, 12, 8)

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
static const raster_event_t g_video_rasters[] = {
	{RASTER_TOP_END, raster_playfield}, {RASTER_HUD, raster_hud},
	{RASTER_END, raster_end}};

u8 video_init(void) {

	/* Configure Mode 1 and standard 320x200 display. */
	cpct_setVideoMode(VIDEO_MODE);
	cpct_waitVSYNCStart();

	cpct_setCRTCReg(1, VIDEO_SCREEN_BYTES / 2u);
	cpct_setCRTCReg(2, 46);
	cpct_setCRTCReg(6, VIDEO_SCREEN_HEIGHT / VIDEO_CHAR_HEIGHT);
	cpct_setCRTCReg(7, 30);
	cpct_setCRTCReg(9, VIDEO_CHAR_HEIGHT - 1u);

	/* Screen memory at 0xC000. */
	cpct_setCRTCReg(12, (u8)(VIDEO_CRTC_START >> 8));
	cpct_setCRTCReg(13, (u8)VIDEO_CRTC_START);

	cpct_memset((void *)VIDEO_VRAM_BASE, 0, VIDEO_VRAM_SIZE);

	/* Keep the original startup order: page in the ASIC after VRAM clear.
	 */
	hardware_asic_init();

	/* Initially establish a black palette. */
	for (u8 pen = 0; pen < 16; ++pen)
		cpct_asicSetPalColour(pen, 0);

	cpct_asicSetBorder(0);

	/* Construct the static display while all screen pens are black. */
	layout_draw();

	/* Pens 1-3 remain fixed; the existing PRIs change only pen 0. */
	cpct_asicSetPalColour(1, COLOUR_SHADOW);
	cpct_asicSetPalColour(2, COLOUR_METAL);
	cpct_asicSetPalColour(3, COLOUR_HIGHLIGHT);
	ASIC_PEN0 = COLOUR_FRAME;

	if (!raster_init(
		    g_video_rasters, (u8)(sizeof(g_video_rasters) /
					     sizeof(g_video_rasters[0])))) {

		cpct_asicSetBorder(cpctm_asicColor(15, 0, 0));
		return 0;
	}

	return 1;
}
