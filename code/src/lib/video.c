#include "lib/video.h"
#include "lib/hardware.h"
#include "lib/hud.h"
#include "lib/layout.h"
#include "lib/raster.h"
#include "lib/scroll.h"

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

#if NM2GX_STATIONARY_SEPARATOR

#if NM2GX_SEPARATOR_TRACE
#define COLOUR_SEPARATOR cpctm_asicColor(15, 0, 15)
#else
#define COLOUR_SEPARATOR cpctm_asicColor(0, 0, 0)
#endif

static void separator_init(void) {

	/* Called before hardware_asic_init(), when the CPU can see physical
	 * RAM at 4000h. Fill three rows in every raster plane with pen 3.
	 * The scrolling diagnostic uses only pens 0-2.
	 *
	 * Explicitly test whether the CRTC can fetch this RAM after the
	 * ASIC register page has been connected.
	 */
	for (u8 raster = 0; raster < 8u; ++raster) {

		u8 *dst = (u8 *)VIDEO_SEPARATOR_RAM + ((u16)raster << 11);
		cpct_memset(dst, 0xFFu, VIDEO_SEPARATOR_PLANE_BYTES);
	}
}

static void arm_separator_split(void) {

	ASIC_SSA_HI = (u8)(VIDEO_SEPARATOR_SSA >> 8);
	ASIC_SSA_LO = (u8)VIDEO_SEPARATOR_SSA;
	/* Select the fixed strip before the transition IRQ runs. */
	ASIC_SPLT = VIDEO_FRAME_BOTTOM_Y - 1u;
}
#endif

#if NM2GX_FIXED_TOP
static void arm_playfield_split(void) {

	u16 start = scroll_get_crtc_start();

	/* Main CRTC start stays fixed at the padded rail in physical RAM.
	 * The moving origin is selected by SSA at the END of line 7.
	 * Keep playfield SSCR active through this split; the uniform padded
	 * rail is insensitive to fine scrolling.
	 */
	ASIC_SSA_HI = (u8)(start >> 8);
	ASIC_SSA_LO = (u8)start;
	ASIC_SPLT = VIDEO_PLAYFIELD_Y - 1u;
}
#endif

/* Display-specific raster actions. */
static void raster_playfield(void) {

	ASIC_PEN0 = COLOUR_PLAYFIELD;
#if NM2GX_HUD_MODE == 2
	/* The previous frame disabled SPLT before leaving its linear section. */
#if NM2GX_STATIONARY_SEPARATOR
#if NM2GX_FIXED_TOP
	/* Playfield uses pens 0-2: changing pen 3 here cannot affect it.
	 * The shared padded bitmap can form both rails.
	 */
#if NM2GX_BOTTOM_RAIL
	ASIC_PEN3 = COLOUR_METAL;
#else
	ASIC_PEN3 = COLOUR_SEPARATOR;
#endif
#endif
	arm_separator_split();

	/* These limits are safe to set well before the HUD. Doing so here
	 * leaves the short 168-173 PRI interval clear for split/SSCR/R1.
	 */
	cpct_setCRTCReg(4, LINEAR_R4);
	cpct_setCRTCReg(6, LINEAR_R6);
	cpct_setCRTCReg(7, LINEAR_R7);
#else
	arm_hud_split();
#endif
#endif
}

static void raster_hud(void) {

#if NM2GX_BOTTOM_RAIL
	/* SPLT already selected the uniform rail at the end of line 167.
	 * Its first few scanlines are metal with the old fine scroll and
	 * width unchanged. Black out pen 3 BEFORE changing either register.
	 * The existing PRI latency determines the visible rail thickness.
	 */
	ASIC_PEN3 = COLOUR_SEPARATOR;
#endif

#if NM2GX_SCROLL_TEST
	/* Lines 168-175 are a transition strip in this diagnostic.
	 * Clear BOTH fine offsets before the existing split on line 175.
	 * Do not change the proven R9 switch in the next callback.
	 */
	ASIC_SSCR = 0;
#if NM2GX_STATIONARY_SEPARATOR
	/* The first split has already selected a solid, padded strip.
	 * Arm the second split now, while there is still time before 175.
	 */
	arm_hud_split();
#endif
#if NM2GX_SCROLL_SYMMETRIC
	/* Widen the display before the fixed HUD split and R9=0.
	 * The 8-line transition strip absorbs this width change.
	 */
	cpct_setCRTCReg(1, VIDEO_HUD_CRTC_CHARS);
#endif
#endif
	ASIC_PEN0 = COLOUR_HUD;
#if NM2GX_HUD_MODE == 2 && !NM2GX_STATIONARY_SEPARATOR
	/* Change vertical row limits before R9, while C4 is still 21. */
	cpct_setCRTCReg(4, LINEAR_R4);
	cpct_setCRTCReg(6, LINEAR_R6);
	cpct_setCRTCReg(7, LINEAR_R7);
#endif
}

#if NM2GX_HUD_MODE == 2

#if NM2GX_HUD_DMA_TIMER
/* DMA2 is reserved as a one-shot timer. Other DMA interrupt sources
 * must remain inactive with this scheduler (IM 1, one expected IRQ).
 * PAUSE is measured in HSYNC ticks with prescaler zero.
 */
static void hud_dma_init(void) {

	u8 *program = (u8 *)VIDEO_HUD_DMA_PROGRAM;
	u16 pause = 0x1000u | NM2GX_HUD_DMA_PAUSE;

	/* PAUSE N, then INT | STOP. Explicit little-endian words in RAM. */
	program[0] = (u8)pause;
	program[1] = (u8)(pause >> 8);
	program[2] = 0x30u;
	program[3] = 0x40u;

	/* Explicit manual DMA IRQ acknowledgement; no IM 2 needed. */
	ASIC_IVR = 1u;
	ASIC_DCSR = (ASIC_DCSR & ASIC_DMA_OTHER_ENABLES) | ASIC_DMA2_IRQ;
}

static void hud_dma_start(void) {

	ASIC_DMA2_SAR_LO = (u8)VIDEO_HUD_DMA_PROGRAM;
	ASIC_DMA2_SAR_HI = (u8)(VIDEO_HUD_DMA_PROGRAM >> 8);
	ASIC_DMA2_PPR = 0u;
	ASIC_DCSR = (ASIC_DCSR & ASIC_DMA_OTHER_ENABLES) |
		ASIC_DMA2_IRQ | ASIC_DMA2_ENABLE;
}
#endif

static void raster_linear_finish(void) {

#if NM2GX_HUD_DMA_TIMER
	/* The only possible IRQ here should be DMA2. Clear its latch and
	 * explicitly leave the channel stopped. PRI is already armed for
	 * the next frame by the raster scheduler.
	 */
	ASIC_DCSR = (ASIC_DCSR & ASIC_DMA_OTHER_ENABLES) | ASIC_DMA2_IRQ;
#endif

#if NM2GX_HUD_DMA_TRACE
	cpct_asicSetBorder(cpctm_asicColor(15, 0, 15));
#endif

	/* Use the proven VSYNC edge for the exact R9 restoration.
	 * With the timer enabled, only the guard interval is polled.
	 */
	cpct_waitVSYNCStart();
	cpct_setCRTCReg(9, VIDEO_CHAR_HEIGHT - 1u);

	ASIC_SPLT = 0;
	ASIC_PEN0 = COLOUR_FRAME;
	ASIC_PRI = RASTER_TOP_END;
#if NM2GX_STATIONARY_SEPARATOR
	/* After the HUD, prepare pen 3 for the next frame's fixed strip. */
#if NM2GX_FIXED_TOP
	ASIC_PEN3 = COLOUR_METAL;
#else
	ASIC_PEN3 = COLOUR_SEPARATOR;
#endif
#endif
#if NM2GX_SCROLL_TEST
	/* The critical VSYNC/R9 restoration has already happened. */
#if NM2GX_SCROLL_SYMMETRIC
	cpct_setCRTCReg(1, VIDEO_SCROLL_CRTC_CHARS);
#endif
	scroll_commit();
#if NM2GX_FIXED_TOP
	/* Publish the camera origin to SSA only after consuming its movement. */
	arm_playfield_split();
#endif
#endif
#if NM2GX_HUD_DMA_TRACE
	cpct_asicSetBorder(0);
#endif
}

static void raster_linear_hud(void) {

	/* Keep the tested R9 transition and disable normal PRI matches
	 * during the linear HUD (raster 7 cannot match while R9 is zero).
	 */
	cpct_setCRTCReg(9, 0);
	ASIC_PRI = 0xFFu;
#if NM2GX_STATIONARY_SEPARATOR
	/* Do this AFTER the timing-critical R9 write. The first text row
	 * starts two scanlines into the linear HUD.
	 */
	ASIC_PEN3 = COLOUR_HIGHLIGHT;
#endif

#if NM2GX_HUD_DMA_TIMER
	/* Return immediately. DMA2 supplies the scheduler's final IRQ. */
	hud_dma_start();
#else
	raster_linear_finish();
#endif
}
#else
static void raster_end(void) {

	ASIC_PEN0 = COLOUR_FRAME;
}
#endif

/* Events are listed in ascending PRI order; 255 is the DMA sentinel. */
static const raster_event_t g_video_rasters[] = {
	{RASTER_TOP_END, raster_playfield}, {RASTER_HUD, raster_hud},
#if NM2GX_HUD_MODE == 2
	{NM2GX_HUD_SWITCH_PRI, raster_linear_hud},
#if NM2GX_HUD_DMA_TIMER
	/* PRI 255 is a sentinel here, not a physical scanline.
	 * Only DMA2 can interrupt in this phase with R9=0.
	 * Frame publication remains after the final restoration callback. */
	{0xFFu, raster_linear_finish},
#endif
#else
	{RASTER_END, raster_end}
#endif
};

u8 video_init(void) {

	/* Configure Mode 1 and standard 320x200 display. */
	cpct_setVideoMode(VIDEO_MODE);
	cpct_waitVSYNCStart();

	/* Initial width: the HUD entry callback restores 40 if required. */
	cpct_setCRTCReg(1, VIDEO_SCROLL_CRTC_CHARS);
	cpct_setCRTCReg(2, 46);
#if NM2GX_HUD_MODE == 2
	cpct_setCRTCReg(4, 38u);
	cpct_setCRTCReg(5, 0u);
#endif
	cpct_setCRTCReg(6, VIDEO_SCREEN_HEIGHT / VIDEO_CHAR_HEIGHT);
	cpct_setCRTCReg(7, 30);
	cpct_setCRTCReg(9, VIDEO_CHAR_HEIGHT - 1u);

#if NM2GX_FIXED_TOP
	/* Fixed main CRTC start: the camera no longer updates R12/R13. */
	cpct_setCRTCReg(12, (u8)(VIDEO_SEPARATOR_SSA >> 8));
	cpct_setCRTCReg(13, (u8)VIDEO_SEPARATOR_SSA);
#else
	/* Screen memory at 0xC000. */
	cpct_setCRTCReg(12, (u8)(VIDEO_CRTC_START >> 8));
	cpct_setCRTCReg(13, (u8)VIDEO_CRTC_START);
#endif

	cpct_memset((void *)VIDEO_VRAM_BASE, 0, VIDEO_VRAM_SIZE);

#if NM2GX_STATIONARY_SEPARATOR
	/* Start from a freshly reset machine: ASIC page is not yet mapped. */
	separator_init();
#endif

	/* Keep the original startup order: page in the ASIC after VRAM clear.
	 */
	hardware_asic_init();

	/* Initially establish a black palette. */
	for (u8 pen = 0; pen < 16; ++pen)
		cpct_asicSetPalColour(pen, 0);

	cpct_asicSetBorder(0);

	/* Construct the static display while all screen pens are black. */
	#if NM2GX_SCROLL_TEST
	scroll_init();
#else
	layout_draw();
#endif
	hud_draw();

#if NM2GX_HUD_DMA_TIMER
	hud_dma_init();
#endif

#if NM2GX_FIXED_TOP
	arm_playfield_split();
#elif NM2GX_STATIONARY_SEPARATOR
	arm_separator_split();
#elif NM2GX_HUD_MODE != 0
	arm_hud_split();
#endif

	/* Pens 1 and 2 remain fixed; separator mode also switches pen 3. */
	cpct_asicSetPalColour(1, COLOUR_SHADOW);
	cpct_asicSetPalColour(2, COLOUR_METAL);
#if NM2GX_FIXED_TOP
	cpct_asicSetPalColour(3, COLOUR_METAL);
#elif NM2GX_STATIONARY_SEPARATOR
	cpct_asicSetPalColour(3, COLOUR_SEPARATOR);
#else
	cpct_asicSetPalColour(3, COLOUR_HIGHLIGHT);
#endif
	ASIC_PEN0 = COLOUR_FRAME;

	if (!raster_init(
		    g_video_rasters, (u8)(sizeof(g_video_rasters) /
					     sizeof(g_video_rasters[0])))) {

		cpct_asicSetBorder(cpctm_asicColor(15, 0, 0));
		return 0;
	}

	return 1;
}
