#include "lib/scroll.h"
#include "lib/video.h"
#include "lib/hardware.h"

#if NM2GX_SCROLL_TEST

#define SCROLL_RING_MASK 0x03FFu
#define SCROLL_ROW_WORDS VIDEO_SCROLL_CRTC_CHARS
#define SCROLL_WORD_PIXELS 8u
#define SCROLL_HIDE_LEFT 0x80u

#define SCROLL_LEFT  0x01u
#define SCROLL_RIGHT 0x02u
#define SCROLL_UP    0x04u
#define SCROLL_DOWN  0x08u

/* CRTC address in words, relative to 0x3000 (16 KiB CPC raster ring).
 * Fine X is the hardware rightwards delay in Mode 1 pixels;
 * fine Y is the vertical offset in scanlines.
 * Only the ISR mutates the camera, so the foreground need only publish
 * one byte. Consuming the request prevents stale movement on overruns.
 */
static u16 g_slot;
static u8 g_delay_x;
static u8 g_fine_y;
static volatile u8 g_scroll_request;

/* The pattern is deliberately periodic in physical VRAM, not a world map.
 * Each raster plane has 1024 CRTC words. Sixteen-word pattern repeats
 * exactly across the ring, so any coarse offset has valid video data.
 * The staggered metal marks reveal changes of coarse row as well as X.
 * With pitch 39 the physical pattern also steps sideways by one word
 * each character row; this is expected, not a world-rendering fault.
 */
static void draw_test_ring(void) {

	for (u8 raster = 0; raster < 8u; ++raster) {

		u8 *dst = (u8 *)VIDEO_VRAM_BASE + ((u16)raster << 11);

		for (u16 slot = 0; slot < 1024u; ++slot) {

			u8 b0 = 0;
			u8 b1 = 0;

			if (!raster) {

				b0 = 0xF0u;
				b1 = 0xF0u;
			} else if (!(slot & 3u)) {

				b0 = 0x80u;
			} else if ((slot & 15u) == 1u &&
				(raster == 3u || raster == 4u)) {

				b0 = 0x0Fu;
			}

			*dst++ = b0;
			*dst++ = b1;
		}
	}
}

void scroll_init(void) {

	g_slot = 0;
	g_delay_x = 0;
	g_fine_y = 0;
	g_scroll_request = 0;
	draw_test_ring();
}

void scroll_poll_input(void) {

	u8 request = 0;

	cpct_scanKeyboard_f();

	if (cpct_isKeyPressed(Key_CursorLeft) || cpct_isKeyPressed(Joy0_Left))
		request |= SCROLL_LEFT;
	if (cpct_isKeyPressed(Key_CursorRight) || cpct_isKeyPressed(Joy0_Right))
		request |= SCROLL_RIGHT;
	if (cpct_isKeyPressed(Key_CursorUp) || cpct_isKeyPressed(Joy0_Up))
		request |= SCROLL_UP;
	if (cpct_isKeyPressed(Key_CursorDown) || cpct_isKeyPressed(Joy0_Down))
		request |= SCROLL_DOWN;

	g_scroll_request = request;
}

void scroll_commit(void) {

	u8 request = g_scroll_request;
#if !NM2GX_FIXED_TOP
	u16 old_slot = g_slot;
#endif
	g_scroll_request = 0;

	/* One Mode 1 pixel per frame. The ASIC delay moves right, so
	 * advancing the camera right requires decreasing the fine delay.
	 */
	switch (request & (SCROLL_LEFT | SCROLL_RIGHT)) {

	case SCROLL_RIGHT:
		if (!g_delay_x) {
			++g_slot;
			g_delay_x = SCROLL_WORD_PIXELS - 1u;
		} else
			--g_delay_x;
		break;

	case SCROLL_LEFT:
		if (g_delay_x == SCROLL_WORD_PIXELS - 1u) {
			--g_slot;
			g_delay_x = 0;
		} else
			++g_delay_x;
		break;
	}

	/* One scanline per frame. Coarse Y uses the actual playfield R1 pitch. */
	switch (request & (SCROLL_UP | SCROLL_DOWN)) {

	case SCROLL_DOWN:
		if (g_fine_y == 7u) {
			g_slot += SCROLL_ROW_WORDS;
			g_fine_y = 0;
		} else
			++g_fine_y;
		break;

	case SCROLL_UP:
		if (!g_fine_y) {
			g_slot -= SCROLL_ROW_WORDS;
			g_fine_y = 7u;
		} else
			--g_fine_y;
		break;
	}

	g_slot &= SCROLL_RING_MASK;

#if !NM2GX_FIXED_TOP
	if (g_slot != old_slot) {

		u16 start = VIDEO_CRTC_START | g_slot;
		cpct_setCRTCReg(12, (u8)(start >> 8));
		cpct_setCRTCReg(13, (u8)start);
	}
#endif

	/* SSCR is cleared before the HUD in every frame, so restore even
	 * when the camera is stationary. Fine X is in Mode 2 pixels.
	 */
	ASIC_SSCR = SCROLL_HIDE_LEFT | (g_fine_y << 4) | (g_delay_x << 1);
}

u16 scroll_get_crtc_start(void) {

	return VIDEO_CRTC_START | g_slot;
}

#endif
