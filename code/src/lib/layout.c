#include "lib/layout.h"
#include "lib/video.h"

/* Mode 1 bytes filled with the same pen in all four pixels. */
#define PEN_BACKGROUND 0x00u
#define PEN_SHADOW 0xF0u
#define PEN_METAL 0x0Fu
#define PEN_HIGHLIGHT 0xFFu

#define SIDE_BYTES VIDEO_PLAYFIELD_X_BYTES
#define RIGHT_X (SIDE_BYTES + VIDEO_PLAYFIELD_WIDTH_BYTES)

/* Coordinates: x/width in bytes, y/height in scanlines.
 * All callers use known, in-bounds static rectangles. */
static void fill_rect(u8 x, u8 y, u8 width, u8 height, u8 pattern) {

	if (!width || !height)
		return;

	for (u8 row = 0; row < height; ++row) {

		u8 *dst =
			cpct_getScreenPtr((void *)VIDEO_VRAM_BASE, x, y + row);

		if (width == 1u)
			*dst = pattern;
		else
			cpct_memset(dst, pattern, width);
	}
}

static void draw_playfield(void) {

	fill_rect(SIDE_BYTES, VIDEO_PLAYFIELD_Y, VIDEO_PLAYFIELD_WIDTH_BYTES,
		VIDEO_PLAYFIELD_HEIGHT, PEN_BACKGROUND);

	/* A subtle 32x16-pixel reference grid for future scrolling tests.
	 * 0x80 is one pen-1 pixel followed by three pen-0 pixels. */
	for (u8 x = SIDE_BYTES + 8u; x < RIGHT_X; x += 8u)
		fill_rect(x, VIDEO_PLAYFIELD_Y, 1u, VIDEO_PLAYFIELD_HEIGHT,
			0x80u);

	for (u8 y = VIDEO_PLAYFIELD_Y + 16u; y < VIDEO_FRAME_BOTTOM_Y; y += 16u)
		fill_rect(SIDE_BYTES, y, VIDEO_PLAYFIELD_WIDTH_BYTES, 1u,
			PEN_SHADOW);
}

static void draw_frame(void) {

	/* Top and bottom rails, with bevels. */
	fill_rect(0, 0, VIDEO_SCREEN_BYTES, VIDEO_FRAME_TOP_HEIGHT, PEN_METAL);
	fill_rect(0, 0, VIDEO_SCREEN_BYTES, 1u, PEN_HIGHLIGHT);
	fill_rect(0, 2u, VIDEO_SCREEN_BYTES, 2u, PEN_BACKGROUND);
	fill_rect(0, VIDEO_FRAME_TOP_HEIGHT - 1u, VIDEO_SCREEN_BYTES, 1u,
		PEN_SHADOW);

	fill_rect(0, VIDEO_FRAME_BOTTOM_Y, VIDEO_SCREEN_BYTES,
		VIDEO_FRAME_BOTTOM_HEIGHT, PEN_METAL);
	fill_rect(0, VIDEO_FRAME_BOTTOM_Y, VIDEO_SCREEN_BYTES, 1u, PEN_SHADOW);
	fill_rect(0, VIDEO_HUD_Y - 1u, VIDEO_SCREEN_BYTES, 1u, PEN_HIGHLIGHT);

	/* The permanently stationary rails for this first prototype. */
	fill_rect(0, VIDEO_PLAYFIELD_Y, SIDE_BYTES, VIDEO_PLAYFIELD_HEIGHT,
		PEN_METAL);
	fill_rect(SIDE_BYTES - 1u, VIDEO_PLAYFIELD_Y, 1u,
		VIDEO_PLAYFIELD_HEIGHT, PEN_SHADOW);
	fill_rect(RIGHT_X, VIDEO_PLAYFIELD_Y, SIDE_BYTES,
		VIDEO_PLAYFIELD_HEIGHT, PEN_SHADOW);
	fill_rect(VIDEO_SCREEN_BYTES - 1u, VIDEO_PLAYFIELD_Y, 1u,
		VIDEO_PLAYFIELD_HEIGHT, PEN_METAL);

	/* Corner caps. */
	fill_rect(0, 0, 4u, 3u, PEN_HIGHLIGHT);
	fill_rect(VIDEO_SCREEN_BYTES - 4u, 0, 4u, 3u, PEN_HIGHLIGHT);
	fill_rect(0, VIDEO_HUD_Y - 3u, 4u, 3u, PEN_HIGHLIGHT);
	fill_rect(VIDEO_SCREEN_BYTES - 4u, VIDEO_HUD_Y - 3u, 4u, 3u,
		PEN_HIGHLIGHT);
}

void layout_draw(void) {

	draw_playfield();
	draw_frame();
}
