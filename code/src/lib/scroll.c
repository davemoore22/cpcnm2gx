#include "lib/scroll.h"
#include "lib/video.h"
#include "lib/hardware.h"
#include "lib/floor.h"
#include "lib/raster.h"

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

#if NM2GX_ISO_FLOOR
/* Foreground-owned coordinates of the prepared camera. The ISR only
 * consumes the one-byte request after all incoming edges are drawn. */
static u16 g_world_y;
#if NM2GX_ISO_SCROLL_XY
static u16 g_world_x;
#endif
#else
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

#endif

void scroll_init(void) {

	g_slot = 0;
	g_delay_x = 0;
	g_fine_y = 0;
	g_scroll_request = 0;
#if NM2GX_ISO_FLOOR
	g_world_y = 0;
#if NM2GX_ISO_SCROLL_XY
	g_world_x = 0;
#endif
	floor_init();
#else
	draw_test_ring();
#endif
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

#if NM2GX_ISO_SCROLL_XY
	/* At fine delay zero the first CRTC word of every row is invisible.
	 * Right: recycle the next row's hidden word as our new right edge.
	 * Left: regenerate our own hidden word before it becomes visible.
	 * Neither operation changes pixels displayed by the current camera.
	 */
	if (g_scroll_request)
		return;

	u16 next_x = g_world_x;
	u16 next_y = g_world_y;
	u8 movement = 0;

	switch (request & (SCROLL_LEFT | SCROLL_RIGHT)) {
	case SCROLL_RIGHT:
		if (g_world_x < FLOOR_WORLD_WIDTH - VIDEO_SCROLL_BYTES * 4u) {
			if (!(g_world_x & 7u))
				floor_draw_column(g_world_y,
					(u8)(g_world_x >> 3) + VIDEO_SCROLL_CRTC_CHARS);
			++next_x;
			movement |= SCROLL_RIGHT;
		}
		break;
	case SCROLL_LEFT:
		if (g_world_x) {
			if (!(g_world_x & 7u))
				floor_draw_column(g_world_y, (u8)(g_world_x >> 3));
			--next_x;
			movement |= SCROLL_LEFT;
		}
		break;
	}

	/* Coarse X is rounded UP because SSCR delays pixels to the right.
	 * A new vertical line uses the proposed X, after the column update.
	 * When aligned, omit the hidden first word: on a diagonal left/down
	 * coarse step it aliases the previous viewport's last word.
	 */
	u8 next_word = (u8)((next_x + 7u) >> 3);
	u8 skip_first = !(next_x & 7u);

	switch (request & (SCROLL_UP | SCROLL_DOWN)) {
	case SCROLL_DOWN:
		if (g_world_y < FLOOR_WORLD_HEIGHT - VIDEO_PLAYFIELD_HEIGHT) {
			floor_draw_span(g_world_y + VIDEO_PLAYFIELD_HEIGHT,
					next_word, skip_first);
			++next_y;
			movement |= SCROLL_DOWN;
		}
		break;
	case SCROLL_UP:
		if (g_world_y) {
			--next_y;
			floor_draw_span(next_y, next_word, skip_first);
			movement |= SCROLL_UP;
		}
		break;
	}

	g_world_x = next_x;
	g_world_y = next_y;
	request = movement;
#elif NM2GX_ISO_FLOOR
	/* Vertical-only streaming experiment. Never publish movement before
	 * the incoming line is finished. A missed frame simply holds position.
	 * The previous request must be consumed before preparing another one.
	 */
	if (g_scroll_request)
		return;

	switch (request & (SCROLL_UP | SCROLL_DOWN)) {
	case SCROLL_DOWN:
		if (g_world_y >= FLOOR_WORLD_HEIGHT - VIDEO_PLAYFIELD_HEIGHT)
			return;
		floor_draw_line(g_world_y + VIDEO_PLAYFIELD_HEIGHT);
		++g_world_y;
		request = SCROLL_DOWN;
		break;
	case SCROLL_UP:
		if (!g_world_y)
			return;
		--g_world_y;
		floor_draw_line(g_world_y);
		request = SCROLL_UP;
		break;
	default:
		return;
	}
#endif
	g_scroll_request = request;
}

void scroll_commit(void) {

	u8 request = 0;
#if !NM2GX_FIXED_TOP
	u16 old_slot = g_slot;
#endif

#if NM2GX_UPDATE_DIVISOR == 2
	/* This is the final raster callback, BEFORE raster.c increments the
	 * frame counter. Consume requests only when the frame about to be
	 * published is even. Odd frames retain the pending movement.
	 */
	if (raster_get_frame() & 1u)
#endif
	{
		request = g_scroll_request;
		g_scroll_request = 0;
	}

	/* Always restore SSCR below, including non-update frames: the HUD
	 * clears it every refresh. The full raster schedule remains 50 Hz. */

	/* One Mode 1 pixel per game update. The ASIC delay moves right, so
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

	/* One scanline per game update. Coarse Y uses the actual playfield R1 pitch. */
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
