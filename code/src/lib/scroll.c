#include "lib/scroll.h"
#include "lib/video.h"
#include "lib/hardware.h"
#include "lib/floor.h"
#include "lib/raster.h"
#include "lib/profile.h"

#define SCROLL_RING_MASK 0x03FFu
#define SCROLL_ROW_WORDS VIDEO_SCROLL_CRTC_CHARS
#define SCROLL_WORD_PIXELS 8u
#define SCROLL_HIDE_LEFT 0x80u

/* Edge recycling relies on a step that divides a CRTC word and raster
 * group. World travel must also be aligned so a boundary never forces a
 * partial step (which could expose a word before it has been prepared).
 */
#if SCROLL_WORD_PIXELS % SCROLL_STEP || VIDEO_CHAR_HEIGHT % SCROLL_STEP || \
    (FLOOR_WORLD_WIDTH - VIDEO_SCROLL_BYTES * 4u) % SCROLL_STEP || \
    (FLOOR_WORLD_HEIGHT - VIDEO_PLAYFIELD_HEIGHT) % SCROLL_STEP
#error Camera step must divide the hardware units and world travel.
#endif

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

/* Foreground-owned coordinates of the prepared camera. The ISR only
 * consumes the one-byte request after all incoming edges are drawn. */
static u16 g_world_y;
static u16 g_world_x;

void scroll_init(void) {

	g_slot = 0;
	g_delay_x = 0;
	g_fine_y = 0;
	g_scroll_request = 0;
	g_world_y = 0;
	g_world_x = 0;
	floor_init();
}

u8 scroll_poll_input(void) {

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

	/* Opposite keys cancel. Player collision is separate from camera limits. */
	if ((request & (SCROLL_LEFT | SCROLL_RIGHT)) == (SCROLL_LEFT | SCROLL_RIGHT))
		request &= ~(SCROLL_LEFT | SCROLL_RIGHT);
	if ((request & (SCROLL_UP | SCROLL_DOWN)) == (SCROLL_UP | SCROLL_DOWN))
		request &= ~(SCROLL_UP | SCROLL_DOWN);
	return g_scroll_request ? 0 : request;
}

u8 scroll_follow(u16 target_x, u16 target_y) {

	u8 request = 0;

	if (target_x < g_world_x && g_world_x)
		request |= SCROLL_LEFT;
	else if (target_x > g_world_x &&
		g_world_x < FLOOR_WORLD_WIDTH - VIDEO_SCROLL_BYTES * 4u)
		request |= SCROLL_RIGHT;

	if (target_y < g_world_y && g_world_y)
		request |= SCROLL_UP;
	else if (target_y > g_world_y &&
		g_world_y < FLOOR_WORLD_HEIGHT - VIDEO_PLAYFIELD_HEIGHT)
		request |= SCROLL_DOWN;

	return request;
}

void scroll_prepare(u8 request) {

	/* At fine delay zero the first CRTC word of every row is invisible.
	 * Right: recycle the next row's hidden word as our new right edge.
	 * Left: regenerate our own hidden word before it becomes visible.
	 * The two-pixel step divides a word, so an update never crosses an
	 * aligned X position halfway through its movement. The incoming
	 * word is always invisible to the old camera when written.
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
			next_x += SCROLL_STEP;
			movement |= SCROLL_RIGHT;
		}
		break;
	case SCROLL_LEFT:
		if (g_world_x) {
			if (!(g_world_x & 7u))
				floor_draw_column(g_world_y, (u8)(g_world_x >> 3));
			next_x -= SCROLL_STEP;
			movement |= SCROLL_LEFT;
		}
		break;
	}

	/* Coarse X is rounded UP because SSCR delays pixels to the right.
	 * Both new vertical lines use the proposed X after the column update.
	 * When aligned, omit the hidden first word: on a diagonal left/down
	 * coarse step it aliases the previous viewport's last word.
	 */
	u8 next_word = (u8)((next_x + 7u) >> 3);
	u8 skip_first = !(next_x & 7u);

#if NM2GX_PROFILE == 2
	/* Green is horizontal edge work; yellow isolates vertical spans. */
	if (request & (SCROLL_UP | SCROLL_DOWN))
		cpct_asicSetBorder(cpctm_asicColor(15, 15, 0));
#endif

	switch (request & (SCROLL_UP | SCROLL_DOWN)) {
	case SCROLL_DOWN:
		if (g_world_y < FLOOR_WORLD_HEIGHT - VIDEO_PLAYFIELD_HEIGHT) {
			for (u8 line = 0; line < SCROLL_STEP; ++line)
				floor_draw_span(g_world_y + VIDEO_PLAYFIELD_HEIGHT + line,
						next_word, skip_first);
			next_y += SCROLL_STEP;
			movement |= SCROLL_DOWN;
		}
		break;
	case SCROLL_UP:
		if (g_world_y) {
			next_y -= SCROLL_STEP;
			for (u8 line = 0; line < SCROLL_STEP; ++line)
				floor_draw_span(next_y + line, next_word, skip_first);
			movement |= SCROLL_UP;
		}
		break;
	}

	g_world_x = next_x;
	g_world_y = next_y;
	request = movement;
	g_scroll_request = request;
}

void scroll_commit(void) {

	u8 request = 0;

	/* This is the final raster callback, BEFORE raster.c increments the
	 * frame counter. Consume requests only when the frame about to be
	 * published is even. Odd frames retain the pending movement.
	 */
	if (raster_get_frame() & 1u)
	{
		request = g_scroll_request;
		g_scroll_request = 0;
	}

	/* Always restore SSCR below, including non-update frames: the HUD
	 * clears it every refresh. The full raster schedule remains 50 Hz. */

	/* Two Mode 1 pixels per game update. The ASIC delay moves right, so
	 * advancing the camera right requires decreasing the fine delay.
	 */
	switch (request & (SCROLL_LEFT | SCROLL_RIGHT)) {

	case SCROLL_RIGHT:
		if (!g_delay_x) {
			++g_slot;
			g_delay_x = SCROLL_WORD_PIXELS - SCROLL_STEP;
		} else
			g_delay_x -= SCROLL_STEP;
		break;

	case SCROLL_LEFT:
		if (g_delay_x == SCROLL_WORD_PIXELS - SCROLL_STEP) {
			--g_slot;
			g_delay_x = 0;
		} else
			g_delay_x += SCROLL_STEP;
		break;
	}

	/* Two scanlines per game update. Coarse Y uses the actual playfield R1 pitch. */
	switch (request & (SCROLL_UP | SCROLL_DOWN)) {

	case SCROLL_DOWN:
		if (g_fine_y == VIDEO_CHAR_HEIGHT - SCROLL_STEP) {
			g_slot += SCROLL_ROW_WORDS;
			g_fine_y = 0;
		} else
			g_fine_y += SCROLL_STEP;
		break;

	case SCROLL_UP:
		if (!g_fine_y) {
			g_slot -= SCROLL_ROW_WORDS;
			g_fine_y = VIDEO_CHAR_HEIGHT - SCROLL_STEP;
		} else
			g_fine_y -= SCROLL_STEP;
		break;
	}

	g_slot &= SCROLL_RING_MASK;

	/* SSCR is cleared before the HUD in every frame, so restore even
	 * when the camera is stationary. Fine X is in Mode 2 pixels.
	 */
	ASIC_SSCR = SCROLL_HIDE_LEFT | (g_fine_y << 4) | (g_delay_x << 1);
}

u16 scroll_get_crtc_start(void) {

	return VIDEO_CRTC_START | g_slot;
}

void scroll_get_camera(u16 *x, u16 *y) {

	*x = g_world_x;
	*y = g_world_y;
}
