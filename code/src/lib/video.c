#include "lib/video.h"
#include "lib/hardware.h"
#include "lib/hud.h"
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

/* 312-line frame, with VSYNC starting at physical line 240:
 * 22 rows of 8 lines + 64 rows of 1 line + 9 rows of 8 lines.
 * During the middle section the CRTC row counter advances every line.
 * C4 is 46 at the end of the visible HUD and 86 at VSYNC.
 */
#if NM2GX_HUD_MODE == 2
#define LINEAR_R4 94u
#define LINEAR_R6 46u
#define LINEAR_R7 86u
#endif

#if NM2GX_HUD_MODE != 0
static void arm_hud_split(void) {

	/* SSA is a CRTC word address, not a CPU byte address. */
	ASIC_SSA_HI = (u8)(VIDEO_HUD_SSA >> 8);
	ASIC_SSA_LO = (u8)VIDEO_HUD_SSA;
	/* The comparison on the preceding line selects the next line. */
	ASIC_SPLT = VIDEO_HUD_Y - 1u;
}
#endif

/* Display-specific raster actions. */
static void raster_playfield(void) {

	ASIC_PEN0 = COLOUR_PLAYFIELD;
#if NM2GX_HUD_MODE == 2
	/* The previous frame disabled SPLT before leaving its linear section. */
	arm_hud_split();
#endif
}

static void raster_hud(void) {

	ASIC_PEN0 = COLOUR_HUD;
#if NM2GX_HUD_MODE == 2
	/* Change vertical row limits before R9, while C4 is still 21. */
	cpct_setCRTCReg(4, LINEAR_R4);
	cpct_setCRTCReg(6, LINEAR_R6);
	cpct_setCRTCReg(7, LINEAR_R7);
#endif
}

#if NM2GX_HUD_MODE == 2
static void raster_linear_hud(void) {

	/* First attempt: switch at the end of the bottom frame / first HUD line.
	 * PRI comparisons use CRTC row/raster counters, NOT physical scanlines
	 * once R9 changes. Do not arm a normal line-202 IRQ in this region.
	 */
	cpct_setCRTCReg(9, 0);
	ASIC_PRI = 0xFFu; /* R9=0 cannot match raster 7. */

	/* Proof of concept only: busy-poll the VSYNC signal inside this ISR.
	 * At VSYNC (C4=86, C9=0), restore normal 8-line rows.
	 * No gameplay/sound work should depend on this callback being short.
	 */
	cpct_waitVSYNCStart();
	cpct_setCRTCReg(9, VIDEO_CHAR_HEIGHT - 1u);

	ASIC_SPLT = 0; /* Avoid a repeated split while C4 traverses the border. */
	ASIC_PEN0 = COLOUR_FRAME;
	ASIC_PRI = RASTER_TOP_END; /* The scheduler has wrapped to this event. */
}
#else
static void raster_end(void) {

	ASIC_PEN0 = COLOUR_FRAME;
}
#endif

/* Events run in ascending scanline order and repeat every frame. */
static const raster_event_t g_video_rasters[] = {
	{RASTER_TOP_END, raster_playfield}, {RASTER_HUD, raster_hud},
#if NM2GX_HUD_MODE == 2
	{NM2GX_HUD_SWITCH_PRI, raster_linear_hud}
#else
	{RASTER_END, raster_end}
#endif
};

u8 video_init(void) {

	/* Configure Mode 1 and standard 320x200 display. */
	cpct_setVideoMode(VIDEO_MODE);
	cpct_waitVSYNCStart();

	cpct_setCRTCReg(1, VIDEO_SCREEN_BYTES / 2u);
	cpct_setCRTCReg(2, 46);
#if NM2GX_HUD_MODE == 2
	cpct_setCRTCReg(4, 38u);
	cpct_setCRTCReg(5, 0u);
#endif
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
	hud_draw();

#if NM2GX_HUD_MODE != 0
	arm_hud_split();
#endif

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
