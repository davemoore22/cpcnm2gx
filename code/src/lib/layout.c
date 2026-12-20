#include "lib/layout.h"
#include "lib/video.h"

/* Mode 1 bytes filled with the same pen in all four pixels. */
#define PEN_BACKGROUND 0x00u
#define PEN_SHADOW 0xF0u
#define PEN_METAL 0x0Fu
#define PEN_HIGHLIGHT 0xFFu

#define SIDE_BYTES VIDEO_PLAYFIELD_X_BYTES
#define RIGHT_X (SIDE_BYTES + VIDEO_PLAYFIELD_WIDTH_BYTES)

/* Original, minimal 5x7 font. 0-9, then A-Z; glyphs occupy 8x8 cells.
 * Each row stores five bits, MSB at the left. No firmware ROM required. */
static const u8 g_font[][7] = {
	{14, 17, 19, 21, 25, 17, 14}, /* 0 */
	{4, 12, 4, 4, 4, 4, 14}, {14, 17, 1, 2, 4, 8, 31},
	{30, 1, 1, 14, 1, 1, 30}, {2, 6, 10, 18, 31, 2, 2},
	{31, 16, 16, 30, 1, 1, 30}, {6, 8, 16, 30, 17, 17, 14},
	{31, 1, 2, 4, 8, 8, 8}, {14, 17, 17, 14, 17, 17, 14},
	{14, 17, 17, 15, 1, 2, 12},   /* 9 */
	{14, 17, 17, 31, 17, 17, 17}, /* A */
	{30, 17, 17, 30, 17, 17, 30}, {14, 17, 16, 16, 16, 17, 14},
	{30, 17, 17, 17, 17, 17, 30}, {31, 16, 16, 30, 16, 16, 31},
	{31, 16, 16, 30, 16, 16, 16}, {14, 17, 16, 23, 17, 17, 15},
	{17, 17, 17, 31, 17, 17, 17}, {14, 4, 4, 4, 4, 4, 14},
	{7, 2, 2, 2, 18, 18, 12}, {17, 18, 20, 24, 20, 18, 17},
	{16, 16, 16, 16, 16, 16, 31}, {17, 27, 21, 21, 17, 17, 17},
	{17, 25, 21, 19, 17, 17, 17}, {14, 17, 17, 17, 17, 17, 14},
	{30, 17, 17, 30, 16, 16, 16}, {14, 17, 17, 17, 21, 18, 13},
	{30, 17, 17, 30, 20, 18, 17}, {15, 16, 16, 14, 1, 1, 30},
	{31, 4, 4, 4, 4, 4, 4}, {17, 17, 17, 17, 17, 17, 14},
	{17, 17, 17, 17, 17, 10, 4}, {17, 17, 17, 21, 21, 21, 10},
	{17, 17, 10, 4, 10, 17, 17}, {17, 17, 10, 4, 4, 4, 4},
	{31, 1, 2, 4, 8, 16, 31} /* Z */
};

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

/* Draw a foreground pen-3 nibble over pen 0 (both Mode 1 bitplanes). */
static u8 font_byte(u8 nibble) {

	return (u8)((nibble << 4) | nibble);
}

static void draw_text(u8 x, u8 y, const char *text) {

	while (*text) {

		const u8 *glyph = 0;
		char c = *text++;

		if (c >= '0' && c <= '9')
			glyph = g_font[c - '0'];
		else if (c >= 'A' && c <= 'Z')
			glyph = g_font[10 + c - 'A'];

		for (u8 row = 0; row < 8u; ++row) {

			u8 bits = (glyph && row < 7u) ? glyph[row] : 0;
			u8 *dst = cpct_getScreenPtr(
				(void *)VIDEO_VRAM_BASE, x, y + row);

			dst[0] = font_byte(bits >> 1);
			dst[1] = font_byte((bits & 1u) << 3);
		}

		x += 2u;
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

static void draw_hud(void) {

	fill_rect(0, VIDEO_HUD_Y, VIDEO_SCREEN_BYTES, VIDEO_HUD_HEIGHT,
		PEN_BACKGROUND);
	fill_rect(0, VIDEO_HUD_Y, VIDEO_SCREEN_BYTES, 1u, PEN_SHADOW);
	fill_rect(
		0, VIDEO_SCREEN_HEIGHT - 1u, VIDEO_SCREEN_BYTES, 1u, PEN_METAL);

	/* Five columns. */
	fill_rect(19u, VIDEO_HUD_Y + 2u, 1u, 20u, PEN_SHADOW);
	fill_rect(39u, VIDEO_HUD_Y + 2u, 1u, 20u, PEN_SHADOW);
	fill_rect(56u, VIDEO_HUD_Y + 2u, 1u, 20u, PEN_SHADOW);
	fill_rect(68u, VIDEO_HUD_Y + 2u, 1u, 20u, PEN_SHADOW);

	draw_text(2u, VIDEO_HUD_Y + 2u, "ENERGY");
	draw_text(21u, VIDEO_HUD_Y + 2u, "WEAPON");
	draw_text(41u, VIDEO_HUD_Y + 2u, "SCORE");
	draw_text(58u, VIDEO_HUD_Y + 2u, "LIVES");
	draw_text(70u, VIDEO_HUD_Y + 2u, "WAVE");

	/* Illustrative values only, not game state. */
	for (u8 i = 0; i < 8u; ++i)
		fill_rect(2u + i * 2u, VIDEO_HUD_Y + 13u, 1u, 7u,
			i < 6u ? PEN_HIGHLIGHT : PEN_SHADOW);

	draw_text(21u, VIDEO_HUD_Y + 13u, "SHURIKEN");
	draw_text(41u, VIDEO_HUD_Y + 13u, "000000");
	draw_text(58u, VIDEO_HUD_Y + 13u, "03");
	draw_text(70u, VIDEO_HUD_Y + 13u, "01");
}

void layout_draw(void) {

	draw_playfield();
	draw_frame();
	draw_hud();
}
