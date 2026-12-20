#include "lib/floor.h"
#include "lib/video.h"

#if NM2GX_ISO_FLOOR

/* 32x16 projected diamond lattice: x +/- 2*y = 0 modulo 32.
 * Prepacked Mode 1 pen 1 mortar on pen 0. No per-pixel maths at runtime.
 * Pen 3 belongs to the raster frame/HUD and is never used here.
 */
static const u8 g_floor_pattern[16][8] = {
	{0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u},
	{0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u},
	{0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x80u},
	{0x00u, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u, 0x00u},
	{0x00u, 0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x80u, 0x00u},
	{0x00u, 0x00u, 0x20u, 0x00u, 0x00u, 0x20u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x80u, 0x00u, 0x80u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x20u, 0x20u, 0x00u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x00u, 0x80u, 0x00u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x20u, 0x20u, 0x00u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x80u, 0x00u, 0x80u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x20u, 0x00u, 0x00u, 0x20u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x80u, 0x00u},
	{0x00u, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u, 0x00u},
	{0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x80u},
	{0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u},
};

/* Absolute world rows make the markers distinctive rather than repeating
 * exactly at the physical VRAM wrap. Each value is a diamond centre byte.
 */
static const u8 g_marker_x[32] = {
	4, 36, 12, 60, 20, 52, 28, 68,
	44, 4, 60, 28, 52, 12, 68, 36,
	20, 44, 12, 52, 4, 68, 36, 60,
	28, 20, 68, 44, 4, 36, 52, 12
};

#define FLOOR_SLICE_MASK 0x07FFu

void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first) {

	/* R1=39 words (78 bytes); low 11 bits wrap within each raster plane.
	 * This is the same pitch as the camera, including its hidden left word.
	 */
	u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((world_y & 7u) << 11);
	u8 byte_x = world_word << 1;
	u16 start = ((world_y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;
	u8 first = skip_first ? 2u : 0u;
	u16 offset = (start + first) & FLOOR_SLICE_MASK;
	const u8 *pattern = g_floor_pattern[world_y & 15u];
	u8 phase = (byte_x + first) & 7u;

	for (u8 x = first; x < VIDEO_SCROLL_BYTES; ++x) {
		plane[offset] = pattern[phase];
		phase = (phase + 1u) & 7u;
		offset = (offset + 1u) & FLOOR_SLICE_MASK;
	}

	/* A little metal marker in selected slabs, for tracking world motion.
	 * World height is bounded by the camera; no lookup beyond 32 rows.
	 */
	if ((world_y & 15u) < 2u) {
		u8 marker = g_marker_x[world_y >> 4];
		if (marker >= byte_x + first && marker < byte_x + VIDEO_SCROLL_BYTES)
			plane[(start + marker - byte_x) & FLOOR_SLICE_MASK] = 0x0Fu;
#if NM2GX_ISO_SCROLL_XY
		/* A second set of markers farther into the wider floor. */
		marker += 48u;
		if (marker >= byte_x + first && marker < byte_x + VIDEO_SCROLL_BYTES)
			plane[(start + marker - byte_x) & FLOOR_SLICE_MASK] = 0x0Fu;
#endif
	}
}

void floor_draw_line(u16 world_y) {

	floor_draw_span(world_y, 0, 0);
}

#if NM2GX_ISO_SCROLL_XY
void floor_draw_column(u16 world_y, u8 world_word) {

	u8 byte_x = world_word << 1;
	u8 phase = byte_x & 7u;

	/* Work one raster plane at a time, 20 words per plane. The only
	 * VRAM address arithmetic in the inner loop is the 78-byte row stride.
	 */
	for (u8 r = 0; r < 8u; ++r) {
		u16 y = world_y + r;
		u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((y & 7u) << 11);
		u16 offset = ((y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;

		for (u8 row = 0; row < VIDEO_PLAYFIELD_HEIGHT / 8u; ++row) {
			const u8 *pattern = g_floor_pattern[y & 15u];
			u8 b0 = pattern[phase];

			/* Marker positions are even byte indices, so b1 needs no test. */
			if ((y & 15u) < 2u) {
				u8 marker = g_marker_x[y >> 4];
				if (byte_x == marker || byte_x == marker + 48u)
					b0 = 0x0Fu;
			}

			/* Offset is always even: the second byte cannot cross the plane. */
			plane[offset] = b0;
			plane[offset + 1u] = pattern[phase + 1u];
			offset = (offset + VIDEO_SCROLL_BYTES) & FLOOR_SLICE_MASK;
			y += 8u;
		}
	}
}
#endif

void floor_init(void) {

	for (u16 y = 0; y < VIDEO_PLAYFIELD_HEIGHT; ++y)
		floor_draw_line(y);
}

#endif
