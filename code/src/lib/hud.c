#include "lib/hud.h"
#include "lib/video.h"

/* Mode 1 bytes filled with the same pen in all four pixels. */
#define PEN_BACKGROUND 0x00u
#define PEN_SHADOW 0xF0u
#define PEN_METAL 0x0Fu
#define PEN_HIGHLIGHT 0xFFu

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

/* HUD coordinates are local to the 24-line panel. */
static u8 *hud_ptr(u8 x, u8 y) {

#if NM2GX_HUD_MODE == 2
	return (u8 *)VIDEO_HUD_BASE + (u16)y * VIDEO_SCREEN_BYTES + x;
#elif NM2GX_HUD_MODE == 1
	return cpct_getScreenPtr((void *)VIDEO_HUD_BASE, x, y);
#else
	return cpct_getScreenPtr((void *)VIDEO_VRAM_BASE, x, VIDEO_HUD_Y + y);
#endif
}

/* Coordinates: x/width in bytes, y/height in scanlines.
 * All callers use known, in-bounds static rectangles. */
static void fill_rect(u8 x, u8 y, u8 width, u8 height, u8 pattern) {

	if (!width || !height)
		return;

	for (u8 row = 0; row < height; ++row) {

		u8 *dst =
			hud_ptr(x, y + row);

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
			u8 *dst = hud_ptr(x, y + row);

			dst[0] = font_byte(bits >> 1);
			dst[1] = font_byte((bits & 1u) << 3);
		}

		x += 2u;
	}
}

void hud_draw(void) {

	fill_rect(0, 0, VIDEO_SCREEN_BYTES, VIDEO_HUD_HEIGHT,
		PEN_BACKGROUND);
	fill_rect(0, 0, VIDEO_SCREEN_BYTES, 1u, PEN_SHADOW);
	fill_rect(
		0, VIDEO_HUD_HEIGHT - 1u, VIDEO_SCREEN_BYTES, 1u, PEN_METAL);

	/* Five columns. */
	fill_rect(19u, 2u, 1u, 20u, PEN_SHADOW);
	fill_rect(39u, 2u, 1u, 20u, PEN_SHADOW);
	fill_rect(56u, 2u, 1u, 20u, PEN_SHADOW);
	fill_rect(68u, 2u, 1u, 20u, PEN_SHADOW);

	draw_text(2u, 2u, "ENERGY");
	draw_text(21u, 2u, "WEAPON");
	draw_text(41u, 2u, "SCORE");
	draw_text(58u, 2u, "LIVES");
	draw_text(70u, 2u, "WAVE");

	/* Illustrative values only, not game state. */
	for (u8 i = 0; i < 8u; ++i)
		fill_rect(2u + i * 2u, 13u, 1u, 7u,
			i < 6u ? PEN_HIGHLIGHT : PEN_SHADOW);

	draw_text(21u, 13u, "SHURIKEN");
	draw_text(41u, 13u, "000000");
	draw_text(58u, 13u, "03");
	draw_text(70u, 13u, "01");
}
