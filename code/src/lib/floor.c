#include "lib/floor.h"
#include "lib/video.h"
#include "lib/assets.h"

/* The fixed test cave is pre-projected into a 16x32 grid of 32x16
 * screen-space blocks. Identical blocks share graphics. No pixel
 * projection, masking or tile sorting takes place during scrolling.
 */
#define FLOOR_SLICE_MASK 0x07FFu
#define CAVE_BLOCK_BYTES 8u
#define CAVE_BLOCK_LINES 16u

#if FLOOR_WORLD_WIDTH != 512u || FLOOR_WORLD_HEIGHT != 512u
#error The fixed cave data expects a 512x512 projected world.
#endif

void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first) {

	u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((world_y & 7u) << 11);
	u8 first = skip_first ? 2u : 0u;
	u8 byte_x = (world_word << 1) + first;
	u16 offset = ((world_y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;
	u8 remaining = VIDEO_SCROLL_BYTES - first;
	const u8 *map = ASSETS->cave_map[world_y >> 4];
	u8 row_offset = (world_y & 15u) << 3;

	/* Stop each bulk copy at a block or VRAM plane boundary. Preserve
	 * the hidden word on aligned diagonal scrolls, as before.
	 */
	while (remaining) {
		u8 phase = byte_x & 7u;
		u8 count = CAVE_BLOCK_BYTES - phase;
		u16 available = (FLOOR_SLICE_MASK + 1u) - offset;
		const u8 *src = ASSETS->cave_blocks[map[byte_x >> 3]] + row_offset + phase;

		if (count > remaining)
			count = remaining;
		if ((u16)count > available)
			count = (u8)available;

		cpct_memcpy(plane + offset, src, count);
		remaining -= count;
		byte_x += count;
		offset = (offset + count) & FLOOR_SLICE_MASK;
	}
}

void floor_draw_column(u16 world_y, u8 world_word) {

	u8 block_x = world_word >> 2;
	u8 phase = (world_word & 3u) << 1;
	u8 remaining = VIDEO_PLAYFIELD_HEIGHT;
	u16 offset = ((world_y >> 3) * VIDEO_SCROLL_BYTES + ((u16)world_word << 1)) & FLOOR_SLICE_MASK;

	/* Batch by CRTC character row. Within a batch, successive
	 * scanlines advance by 0x800 in VRAM and eight source bytes.
	 * A 16-line cave block spans exactly two character rows.
	 */
	while (remaining) {
		u8 raster = world_y & 7u;
		u8 count = 8u - raster;
		u8 block = ASSETS->cave_map[world_y >> 4][block_x];
		const u8 *src = ASSETS->cave_blocks[block] + ((world_y & 15u) << 3) + phase;
		u8 *dst = (u8 *)VIDEO_VRAM_BASE + ((u16)raster << 11) + offset;

		if (count > remaining)
			count = remaining;
		remaining -= count;
		world_y += count;
		offset = (offset + VIDEO_SCROLL_BYTES) & FLOOR_SLICE_MASK;

		/* All words are even-aligned and cannot straddle a plane. */
		for (;;) {
			dst[0] = src[0];
			dst[1] = src[1];
			if (!--count)
				break;
			src += CAVE_BLOCK_BYTES;
			dst += 0x800u;
		}
	}
}

void floor_init(void) {

	for (u16 y = 0; y < VIDEO_PLAYFIELD_HEIGHT; ++y)
		floor_draw_span(y, 0, 0);
}

u8 floor_lower_occlusion(u16 world_x, u16 lower_y) {

	/* Sample at the centre of each four-pixel group (stage 3 is
	 * deliberately a whole-row approximation, not diagonal clipping).
	 */
	u8 col = world_x >> 5;
	u8 pixel = 1u << ((world_x >> 2) & 7u);
	u16 foot_y = lower_y + 7u;
	u8 foot_band = foot_y >> 3;
	u8 foot_phase = foot_y & 7u;
	u8 hidden = 0;
	u8 row_bit = 1;

	for (u8 row = 0; row < 8u; ++row) {
		u16 y = lower_y + row;
		u8 block = ASSETS->cave_map[y >> 4][col];
		const u8 *mask = ASSETS->cave_occlusion[block] + ((y & 15u) << 1);

		/* A wall's ground centre is at band*8+7. Same-depth ties
		 * favour the player. Prior bands cannot be in front of feet.
		 */
		if ((y >> 3) == foot_band) {
			if ((mask[1] & pixel) || (foot_phase < 7u && (mask[0] & pixel)))
				hidden |= row_bit;
		} else if (foot_phase < 7u && (mask[1] & pixel)) {
			hidden |= row_bit;
		}
		row_bit <<= 1;
	}
	return hidden;
}
