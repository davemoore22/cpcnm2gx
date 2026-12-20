#include "lib/floor.h"
#include "lib/video.h"

/* 32x16 projected diamond lattice: x +/- 2*y = 0 modulo 32.
 * Prepacked Mode 1 pen 1 mortar on pen 0. No per-pixel maths at runtime.
 * Pen 3 belongs to the raster frame/HUD and is never used here.
 */
/* Four copies of each eight-byte pattern. More ROM/data (384 bytes)
 * allows the foreground to use bulk copies instead of a per-byte loop.
 * The 32-byte row stride is a power of two and column drawing still
 * reads the first eight bytes exactly as before.
 */
#define FLOOR_REPEAT4(a,b,c,d,e,f,g,h) \
	a,b,c,d,e,f,g,h, a,b,c,d,e,f,g,h, \
	a,b,c,d,e,f,g,h, a,b,c,d,e,f,g,h

static const u8 g_floor_pattern[16][32] = {
	{FLOOR_REPEAT4(0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u)},
	{FLOOR_REPEAT4(0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x80u)},
	{FLOOR_REPEAT4(0x00u, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x80u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x20u, 0x00u, 0x00u, 0x20u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x00u, 0x80u, 0x00u, 0x80u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x00u, 0x20u, 0x20u, 0x00u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x00u, 0x00u, 0x80u, 0x00u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x00u, 0x20u, 0x20u, 0x00u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x00u, 0x80u, 0x00u, 0x80u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x20u, 0x00u, 0x00u, 0x20u, 0x00u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x80u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u, 0x00u)},
	{FLOOR_REPEAT4(0x00u, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x80u)},
	{FLOOR_REPEAT4(0x20u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x20u)},
};

/* Border diamonds: use pen 2 inside slabs whose centre is within one
 * half-diamond of a world edge. Mortar remains pen 1. The top pattern
 * can also be reflected vertically for the bottom of the world.
 * Both are prepacked: no isometric division in the renderer.
 */
static const u8 g_floor_edge_y[16][32] = {
	{FLOOR_REPEAT4(0x87u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x2Du, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x2Du)},
	{FLOOR_REPEAT4(0x0Fu, 0x87u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x87u)},
	{FLOOR_REPEAT4(0x0Fu, 0x2Du, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x2Du, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x87u, 0x0Fu, 0x0Fu, 0x0Fu, 0x87u, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x2Du, 0x0Fu, 0x0Fu, 0x2Du, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x0Fu, 0x87u, 0x0Fu, 0x87u, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x0Fu, 0x2Du, 0x2Du, 0x0Fu, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x87u, 0x0Fu, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x0Fu, 0x2Cu, 0x21u, 0x0Fu, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x0Fu, 0x80u, 0x00u, 0x87u, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x2Cu, 0x00u, 0x00u, 0x21u, 0x0Fu, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x0Fu, 0x80u, 0x00u, 0x00u, 0x00u, 0x87u, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x2Cu, 0x00u, 0x00u, 0x00u, 0x00u, 0x21u, 0x0Fu)},
	{FLOOR_REPEAT4(0x0Fu, 0x80u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x87u)},
	{FLOOR_REPEAT4(0x2Cu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x21u)},
};

#undef FLOOR_REPEAT4

/* Pen-2-only masks for the left and right 32 pixels (8 bytes each).
 * OR them over the base pattern so corners combine without extra art.
 */
static const u8 g_floor_edge_x[16][16] = {
	{0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu},
	{0x0Du, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Cu, 0x01u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Du},
	{0x0Fu, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x07u},
	{0x0Fu, 0x0Du, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Cu, 0x00u, 0x00u, 0x01u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Du, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x07u, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Du, 0x0Fu, 0x0Fu, 0x0Cu, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u, 0x0Fu, 0x0Fu, 0x0Du, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Fu, 0x07u, 0x0Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x07u, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Fu, 0x0Du, 0x0Cu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u, 0x0Du, 0x0Fu, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Fu, 0x0Du, 0x0Cu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u, 0x0Du, 0x0Fu, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Fu, 0x07u, 0x0Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x07u, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x0Du, 0x0Fu, 0x0Fu, 0x0Cu, 0x00u, 0x00u, 0x00u, 0x00u, 0x01u, 0x0Fu, 0x0Fu, 0x0Du, 0x0Fu, 0x0Fu},
	{0x0Fu, 0x0Fu, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x00u, 0x00u, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x07u, 0x0Fu},
	{0x0Fu, 0x0Du, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Cu, 0x00u, 0x00u, 0x01u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Du, 0x0Fu},
	{0x0Fu, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x00u, 0x00u, 0x07u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x07u},
	{0x0Du, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Cu, 0x01u, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Fu, 0x0Du},
};

/* Patterns assume a rectangular world aligned to the projected lattice. */
#define FLOOR_EDGE_BYTES 8u
#define FLOOR_WORLD_BYTES (FLOOR_WORLD_WIDTH / 4u)
#define FLOOR_RIGHT_EDGE_BYTE (FLOOR_WORLD_BYTES - FLOOR_EDGE_BYTES)

#if FLOOR_WORLD_WIDTH % 32u || FLOOR_WORLD_HEIGHT % 16u || FLOOR_WORLD_BYTES > 255u
#error Boundary patterns require diamond-aligned dimensions and byte-sized X.
#endif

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

static const u8 *floor_y_edge_pattern(u16 y) {

	if (y < 16u)
		return g_floor_edge_y[y];
	if (y > FLOOR_WORLD_HEIGHT - 16u)
		return g_floor_edge_y[FLOOR_WORLD_HEIGHT - y];
	return 0;
}

/* Side masks depend only on the repeating raster phase, not camera X. */
static void floor_span_edges(u8 *plane, u16 start, u16 y,
		u8 byte_x, u8 first) {

	const u8 *mask = g_floor_edge_x[y & 15u];
	u8 begin = byte_x + first;
	u8 end = byte_x + VIDEO_SCROLL_BYTES;

	/* Skip hidden first word where requested. Both loops touch only
	 * bytes within the newly drawn span, including at ring wrap.
	 */
	for (u8 x = begin; x < end && x < FLOOR_EDGE_BYTES; ++x)
		plane[(start + x - byte_x) & FLOOR_SLICE_MASK] |= mask[x];

	if (end > FLOOR_RIGHT_EDGE_BYTE) {
		u8 x = begin > FLOOR_RIGHT_EDGE_BYTE ? begin : FLOOR_RIGHT_EDGE_BYTE;
		for (; x < end; ++x)
			plane[(start + x - byte_x) & FLOOR_SLICE_MASK] |=
				mask[FLOOR_EDGE_BYTES + x - FLOOR_RIGHT_EDGE_BYTE];
	}
}

void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first) {

	/* R1=39 words (78 bytes); low 11 bits wrap within each raster plane.
	 * This is the same pitch as the camera, including its hidden left word.
	 */
	u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((world_y & 7u) << 11);
	u8 byte_x = world_word << 1;
	u16 start = ((world_y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;
	u8 first = skip_first ? 2u : 0u;
	u16 offset = (start + first) & FLOOR_SLICE_MASK;
	const u8 *pattern = floor_y_edge_pattern(world_y);
	if (!pattern)
		pattern = g_floor_pattern[world_y & 15u];
	u8 phase = (byte_x + first) & 7u;
	u8 remaining = (u8)(VIDEO_SCROLL_BYTES - first);

	/* Each transfer stops at either the pattern boundary or the end
	 * of the 2 KB VRAM plane. Never pass a zero length to cpct_memcpy.
	 * Usually three copies; at most four if a VRAM wrap splits one.
	 */
	while (remaining) {
		u8 count = 32u - phase;
		u16 available = (FLOOR_SLICE_MASK + 1u) - offset;

		if (count > remaining)
			count = remaining;
		if ((u16)count > available)
			count = (u8)available;

		cpct_memcpy(plane + offset, pattern + phase, count);
		remaining -= count;
		phase = (phase + count) & 31u;
		offset = (offset + count) & FLOOR_SLICE_MASK;
	}

	if (byte_x + first < FLOOR_EDGE_BYTES ||
			byte_x + VIDEO_SCROLL_BYTES > FLOOR_RIGHT_EDGE_BYTE)
		floor_span_edges(plane, start, world_y, byte_x, first);

	/* A little metal marker in selected slabs, for tracking world motion.
	 * World height is bounded by the camera; no lookup beyond 32 rows.
	 */
	if ((world_y & 15u) < 2u) {
		u8 marker = g_marker_x[world_y >> 4];
		if (marker >= byte_x + first && marker < byte_x + VIDEO_SCROLL_BYTES)
			plane[(start + marker - byte_x) & FLOOR_SLICE_MASK] = 0x0Fu;
		/* A second set of markers farther into the wider floor. */
		marker += 48u;
		if (marker >= byte_x + first && marker < byte_x + VIDEO_SCROLL_BYTES)
			plane[(start + marker - byte_x) & FLOOR_SLICE_MASK] = 0x0Fu;
	}
}

#define FLOOR_WORD_MASK (FLOOR_SLICE_MASK >> 1)

/* On Z80 u16 stores put the low byte at the lower address. All column
 * addresses are even and the two-byte stores fit in one raster plane.
 */
static u16 floor_pattern_word(const u8 *pattern, u8 phase) {

	return (u16)pattern[phase] | ((u16)pattern[phase + 1u] << 8);
}

void floor_draw_column(u16 world_y, u8 world_word) {

	u8 byte_x = world_word << 1;
	u8 phase = byte_x & 7u;
	u8 side_phase = 0xFFu;
	if (byte_x < FLOOR_EDGE_BYTES)
		side_phase = byte_x;
	else if (byte_x >= FLOOR_RIGHT_EDGE_BYTE)
		side_phase = FLOOR_EDGE_BYTES + byte_x - FLOOR_RIGHT_EDGE_BYTE;

	/* For one raster plane, the floor pattern repeats every two CRTC
	 * rows. Precompute both words once, then write ten pairs. No pattern
	 * lookup, y update, or marker test in the hot loop.
	 */
	for (u8 r = 0; r < 8u; ++r) {
		u16 y = world_y + r;
		u16 *plane = (u16 *)((u8 *)VIDEO_VRAM_BASE + ((y & 7u) << 11));
		u16 offset = ((y >> 3) * VIDEO_SCROLL_CRTC_CHARS + world_word) & FLOOR_WORD_MASK;
		u8 pattern_y = y & 15u;
		u16 a = floor_pattern_word(g_floor_pattern[pattern_y], phase);
		u16 b = floor_pattern_word(g_floor_pattern[pattern_y ^ 8u], phase);

		/* Side diamonds repeat with the normal pattern. Merge the
		 * masks once per plane so the column hot loop is unchanged.
		 */
		if (side_phase != 0xFFu) {
			a |= floor_pattern_word(g_floor_edge_x[pattern_y], side_phase);
			b |= floor_pattern_word(g_floor_edge_x[pattern_y ^ 8u], side_phase);
		}

		for (u8 pair = 0; pair < VIDEO_PLAYFIELD_HEIGHT / 16u; ++pair) {
			plane[offset] = a;
			offset = (offset + VIDEO_SCROLL_CRTC_CHARS) & FLOOR_WORD_MASK;
			plane[offset] = b;
			offset = (offset + VIDEO_SCROLL_CRTC_CHARS) & FLOOR_WORD_MASK;
		}
	}

	/* Only columns intersecting the top/bottom 16 lines need a
	 * secondary overlay. OR the same pattern used by floor_draw_span;
	 * this preserves any side-edge colouring at the corners.
	 */
	u16 end_y = world_y + VIDEO_PLAYFIELD_HEIGHT;
	u16 edge_y = world_y;
	u16 edge_end = world_y;

	/* At 512 lines a 160-line viewport cannot touch both Y edges. */
	if (world_y < 16u)
		edge_end = 16u;
	else if (end_y > FLOOR_WORLD_HEIGHT - 15u) {
		edge_y = FLOOR_WORLD_HEIGHT - 15u;
		edge_end = end_y;
	}

	for (; edge_y < edge_end; ++edge_y) {
		const u8 *pattern = floor_y_edge_pattern(edge_y);
		if (pattern) {
			u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((edge_y & 7u) << 11);
			u16 offset = ((edge_y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;
			plane[offset] |= pattern[phase];
			plane[offset + 1u] |= pattern[phase + 1u];
		}
	}

	/* Sparse overlay: only scan the 10 or 11 slab bands that intersect
	 * the viewport. Markers appear on raster 0/1 and at an even byte X.
	 * The first/last slab can be partially visible, so clip both lines.
	 */
	for (u8 slab = (u8)(world_y >> 4); slab <= (u8)((end_y - 1u) >> 4); ++slab) {
		u8 marker = g_marker_x[slab];

		if (byte_x == marker || byte_x == marker + 48u) {
			u16 y = (u16)slab << 4;
			u16 offset = ((y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;
			u8 *dst = (u8 *)VIDEO_VRAM_BASE + offset;

			if (y >= world_y && y < end_y)
				*dst = 0x0Fu;
			if (y + 1u >= world_y && y + 1u < end_y)
				dst[0x800u] = 0x0Fu;
		}
	}
}

void floor_init(void) {

	for (u16 y = 0; y < VIDEO_PLAYFIELD_HEIGHT; ++y)
		floor_draw_span(y, 0, 0);
}
