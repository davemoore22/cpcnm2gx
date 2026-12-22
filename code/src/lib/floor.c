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

/* A horizontal source span may cover up to eleven dictionary blocks,
 * but the destination is contiguous within one 2 KiB raster plane.
 * Stream the entire run at once. C splits only at the plane wrap. */
#ifdef __SDCC

u8 * volatile g_floor_span_dst;
const u8 * volatile g_floor_span_map;
const u8 * volatile g_floor_span_base;
volatile u8 g_floor_span_phase;
volatile u8 g_floor_span_remaining;

/* No C argument ABI assumptions; preserve IX as the map pointer.
 * Interrupts remain enabled, including during LDIR.
 * All block data is 128 bytes (8 bytes x 16 rows). */
static void floor_copy_span_z80(void) __naked {

	__asm
		push ix
		ld de, (_g_floor_span_dst)
		ld ix, (_g_floor_span_map)

	 nm2gx_span_block:
		/* HL = map entry * 128 + base of selected scanline. */
		ld h, 0(ix)
		ld l, #0
		srl h
		rr l
		ld bc, (_g_floor_span_base)
		add hl, bc

		/* The first fragment may start part-way across a block. */
		ld a, (_g_floor_span_phase)
		ld c, a
		ld b, #0
		add hl, bc
		ld a, #8
		sub c
		ld c, a

		/* BC = min(8 - phase, remaining). Always nonzero. */
		ld a, (_g_floor_span_remaining)
		cp c
		jr nc, nm2gx_span_count
		ld c, a

	 nm2gx_span_count:
		sub c
		ld (_g_floor_span_remaining), a
		ld b, #0
		ldir

		ld a, (_g_floor_span_remaining)
		or a
		jr z, nm2gx_span_done

		/* Stream complete blocks without the fragment checks. A holds
		 * the byte count across the eight LDIs. BC is reloaded for
		 * every block so its post-copy value is immaterial. */
	 nm2gx_span_full:
		inc ix
		cp #8
		jr c, nm2gx_span_tail
		sub #8
		ld h, 0(ix)
		ld l, #0
		srl h
		rr l
		ld bc, (_g_floor_span_base)
		add hl, bc
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		or a
		jr nz, nm2gx_span_full
		jr nm2gx_span_done

	 nm2gx_span_tail:
		ld (_g_floor_span_remaining), a
		xor a
		ld (_g_floor_span_phase), a
		jp nm2gx_span_block

	 nm2gx_span_done:
		pop ix
		ret
	__endasm;
}

static void floor_copy_span_run(u8 *dst, const u8 *map,
		const u8 *base, u8 phase, u8 count) {

	g_floor_span_dst = dst;
	g_floor_span_map = map;
	g_floor_span_base = base;
	g_floor_span_phase = phase;
	g_floor_span_remaining = count;
	floor_copy_span_z80();
}

#else

/* Portable reference implementation used by host-side tests. */
static void floor_copy_span_run(u8 *dst, const u8 *map,
		const u8 *base, u8 phase, u8 count) {

	while (count) {
		u8 run = CAVE_BLOCK_BYTES - phase;
		if (run > count)
			run = count;

		const u8 *src = base + ((u16)*map << 7) + phase;
		cpct_memcpy(dst, src, run);
		count -= run;
		if (!count)
			break;
		dst += run;
		++map;
		phase = 0;
	}
}

#endif

void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first) {

	u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((world_y & 7u) << 11);
	u8 first = skip_first ? 2u : 0u;
	u8 byte_x = (world_word << 1) + first;
	u16 offset = ((world_y >> 3) * VIDEO_SCROLL_BYTES + byte_x) & FLOOR_SLICE_MASK;
	u8 remaining = VIDEO_SCROLL_BYTES - first;
	const u8 *map = ASSETS->cave_map[world_y >> 4];
	const u8 *base = (const u8 *)&ASSETS->cave_blocks + ((world_y & 15u) << 3);
	u16 available = (FLOOR_SLICE_MASK + 1u) - offset;

	/* Preserve exactly the original hidden-word exclusion. The
	 * incoming line spans at most two contiguous destination runs. */
	if ((u16)remaining > available) {
		u8 count = (u8)available;
		floor_copy_span_run(plane + offset, map + (byte_x >> 3),
			base, byte_x & 7u, count);
		remaining -= count;
		byte_x += count;
		offset = 0;
	}

	floor_copy_span_run(plane + offset, map + (byte_x >> 3),
		base, byte_x & 7u, remaining);
}

/* Stream the incoming word through all raster planes in one call.
 * The source blocks are 128-byte aligned, with eight bytes per row.
 * Both addresses are even, so the second byte never crosses a page. */
#ifdef __SDCC
#if VIDEO_SCROLL_BYTES != 78 || VIDEO_PLAYFIELD_HEIGHT != 160 || VIDEO_VRAM_BASE != 0xC000
#error Update the column streamer for this display geometry
#endif
typedef char column_base_check[
	(MEMORY_ASSET_BASE + sizeof(ASSETS->cave_map) == 0x8A00u) ? 1 : -1];
u8 * volatile g_floor_column_dst;
const u8 * volatile g_floor_column_map;
volatile u8 g_floor_column_offset;

static void floor_copy_column_z80(void) __naked {

	__asm
		push ix
		ld ix, (_g_floor_column_map)
		ld de, (_g_floor_column_dst)
		ld a, (_g_floor_column_offset)
		ld b, #160

	 nm2gx_column_block:
		/* HL = 8A00h + block * 128 + offset. */
		ld l, a
		ld a, 0(ix)
		srl a
		jr nc, nm2gx_column_even
		set 7, l
	 nm2gx_column_even:
		add a, #0x8a
		ld h, a

	 nm2gx_column_row:
		ld a, (hl)
		ld (de), a
		inc l
		inc e
		ld a, (hl)
		ld (de), a
		dec b
		jr z, nm2gx_column_done
		dec e
		ld a, l
		add a, #7
		ld l, a
		ld a, d
		add a, #8
		ld d, a
		jr nc, nm2gx_column_row

		/* Plane seven wrapped. Advance the ring by one character row. */
		ld a, e
		add a, #78
		ld e, a
		ld a, d
		adc a, #0
		and #7
		or #0xc0
		ld d, a
		bit 6, l
		jr nz, nm2gx_column_row

		/* Every other wrap crosses a 16-line dictionary block. */
		push de
		ld de, #16
		add ix, de
		pop de
		ld a, l
		and #7
		jr nm2gx_column_block

	 nm2gx_column_done:
		pop ix
		ret
	__endasm;
}

void floor_draw_column(u16 world_y, u8 world_word) {

	u16 offset = ((world_y >> 3) * VIDEO_SCROLL_BYTES + ((u16)world_word << 1)) & FLOOR_SLICE_MASK;
	g_floor_column_dst = (u8 *)VIDEO_VRAM_BASE + ((world_y & 7u) << 11) + offset;
	g_floor_column_map = &ASSETS->cave_map[world_y >> 4][world_word >> 2];
	g_floor_column_offset = ((world_y & 15u) << 3) + ((world_word & 3u) << 1);
	floor_copy_column_z80();
}

#else

static void floor_copy_column_run(u8 *dst, const u8 *src, u8 count) {

	for (;;) {
		dst[0] = src[0];
		dst[1] = src[1];
		if (!--count)
			break;
		src += CAVE_BLOCK_BYTES;
		dst += 0x800u;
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
		floor_copy_column_run(dst, src, count);
	}
}

#endif

/* One batch stays in the same CRTC character row, dictionary block
 * and 2 KiB raster-plane interval. Select width once; the hot loop has
 * no address calculation, clipping, or per-byte branch. */
#ifdef __SDCC

/* Foreground-only job descriptor. Named symbols avoid depending on the
 * SDCC argument ABI. Never called by the raster ISR. Volatile object
 * stores are intentional because the naked routine reads them in ASM. */
u8 * volatile g_floor_run_dst;
const u8 * volatile g_floor_run_src;
const u8 * volatile g_floor_run_mask;
volatile u8 g_floor_run_width;
volatile u8 g_floor_run_rows;

/* Only the inner masked byte kernel is assembly. All clipping, source
 * selection and raster batching remain in C. Interrupts stay enabled.
 * IX is preserved (SDCC frame pointer); no alternate registers used.
 *
 * DE = destination, IX = original cave data, HL = mask/data pairs,
 * B = number of scanlines. Each run advances the three row pointers
 * by 0x800, 8 and 10 bytes respectively. */
static void floor_composite_z80(void) __naked {

	__asm
		push ix
		ld de, (_g_floor_run_dst)
		ld ix, (_g_floor_run_src)
		ld hl, (_g_floor_run_mask)
		ld a, (_g_floor_run_rows)
		ld b, a
		ld a, (_g_floor_run_width)
		cp #1
		jp z, nm2gx_run_1
		cp #2
		jp z, nm2gx_run_2
		cp #3
		jp z, nm2gx_run_3
		cp #4
		jp z, nm2gx_run_4
		jp nm2gx_run_5

	 nm2gx_run_1:
		ld a, 0(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		djnz nm2gx_next_1
		jp nm2gx_run_done
	 nm2gx_next_1:
		ld a, d
		add a, #8
		ld d, a
		inc hl
		inc hl
		inc hl
		inc hl
		inc hl
		inc hl
		inc hl
		inc hl
		push bc
		ld bc, #8
		add ix, bc
		pop bc
		jp nm2gx_run_1

	 nm2gx_run_2:
		ld a, 0(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 1(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		djnz nm2gx_next_2
		jp nm2gx_run_done
	 nm2gx_next_2:
		dec de
		ld a, d
		add a, #8
		ld d, a
		inc hl
		inc hl
		inc hl
		inc hl
		inc hl
		inc hl
		push bc
		ld bc, #8
		add ix, bc
		pop bc
		jp nm2gx_run_2

	 nm2gx_run_3:
		ld a, 0(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 1(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 2(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		djnz nm2gx_next_3
		jp nm2gx_run_done
	 nm2gx_next_3:
		dec de
		dec de
		ld a, d
		add a, #8
		ld d, a
		inc hl
		inc hl
		inc hl
		inc hl
		push bc
		ld bc, #8
		add ix, bc
		pop bc
		jp nm2gx_run_3

	 nm2gx_run_4:
		ld a, 0(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 1(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 2(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 3(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		djnz nm2gx_next_4
		jp nm2gx_run_done
	 nm2gx_next_4:
		dec de
		dec de
		dec de
		ld a, d
		add a, #8
		ld d, a
		inc hl
		inc hl
		push bc
		ld bc, #8
		add ix, bc
		pop bc
		jp nm2gx_run_4

	 nm2gx_run_5:
		ld a, 0(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 1(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 2(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 3(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		inc de
		ld a, 4(ix)
		and (hl)
		inc hl
		or (hl)
		inc hl
		ld (de), a
		djnz nm2gx_next_5
		jp nm2gx_run_done
	 nm2gx_next_5:
		dec de
		dec de
		dec de
		dec de
		ld a, d
		add a, #8
		ld d, a
		push bc
		ld bc, #8
		add ix, bc
		pop bc
		jp nm2gx_run_5

	 nm2gx_run_done:
		pop ix
		ret
	__endasm;
}

static void floor_composite_run(u8 *dst, const u8 *src,
		const u8 *mask, u8 width, u8 rows) {

	g_floor_run_dst = dst;
	g_floor_run_src = src;
	g_floor_run_mask = mask;
	g_floor_run_width = width;
	g_floor_run_rows = rows;
	floor_composite_z80();
}

#else

/* Portable reference implementation for host-side regression tests. */
static void floor_composite_run(u8 *dst, const u8 *src,
		const u8 *mask, u8 width, u8 rows) {

	switch (width) {
	case 1:
		for (;;) {
			dst[0] = (src[0] & mask[0]) | mask[1];
			if (!--rows)
				break;
			dst += 0x800u;
			src += CAVE_BLOCK_BYTES;
			mask += 10u;
		}
		break;
	case 2:
		for (;;) {
			dst[0] = (src[0] & mask[0]) | mask[1];
			dst[1] = (src[1] & mask[2]) | mask[3];
			if (!--rows)
				break;
			dst += 0x800u;
			src += CAVE_BLOCK_BYTES;
			mask += 10u;
		}
		break;
	case 3:
		for (;;) {
			dst[0] = (src[0] & mask[0]) | mask[1];
			dst[1] = (src[1] & mask[2]) | mask[3];
			dst[2] = (src[2] & mask[4]) | mask[5];
			if (!--rows)
				break;
			dst += 0x800u;
			src += CAVE_BLOCK_BYTES;
			mask += 10u;
		}
		break;
	case 4:
		for (;;) {
			dst[0] = (src[0] & mask[0]) | mask[1];
			dst[1] = (src[1] & mask[2]) | mask[3];
			dst[2] = (src[2] & mask[4]) | mask[5];
			dst[3] = (src[3] & mask[6]) | mask[7];
			if (!--rows)
				break;
			dst += 0x800u;
			src += CAVE_BLOCK_BYTES;
			mask += 10u;
		}
		break;
	case 5:
		for (;;) {
			dst[0] = (src[0] & mask[0]) | mask[1];
			dst[1] = (src[1] & mask[2]) | mask[3];
			dst[2] = (src[2] & mask[4]) | mask[5];
			dst[3] = (src[3] & mask[6]) | mask[7];
			dst[4] = (src[4] & mask[8]) | mask[9];
			if (!--rows)
				break;
			dst += 0x800u;
			src += CAVE_BLOCK_BYTES;
			mask += 10u;
		}
		break;
	}
}

#endif

void floor_composite_strip(u16 y, u8 first, u8 width, u8 rows, const u8 *mask) {

	/* Work in raster groups. A cave block spans two groups. Split
	 * horizontally only at a cave block or ring boundary, once per
	 * batch, instead of looking up the background for every row. */
	while (rows) {
		u8 raster = y & 7u;
		u8 count = 8u - raster;
		u8 remaining = width;
		u8 byte_x = first;
		u16 offset = ((y >> 3) * VIDEO_SCROLL_BYTES + first) & FLOOR_SLICE_MASK;
		u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((u16)raster << 11);
		const u8 *map = ASSETS->cave_map[y >> 4];
		u8 row_offset = (y & 15u) << 3;
		const u8 *pairs = mask;

		if (count > rows)
			count = rows;

		while (remaining) {
			u8 phase = byte_x & 7u;
			u8 run = CAVE_BLOCK_BYTES - phase;
			u16 available = (FLOOR_SLICE_MASK + 1u) - offset;
			const u8 *src = ASSETS->cave_blocks[map[byte_x >> 3]] + row_offset + phase;

			if (run > remaining)
				run = remaining;
			if ((u16)run > available)
				run = (u8)available;

			floor_composite_run(plane + offset, src, pairs, run, count);
			remaining -= run;
			byte_x += run;
			offset = (offset + run) & FLOOR_SLICE_MASK;
			pairs += run << 1;
		}

		rows -= count;
		if (!rows)
			break;
		y += count;
		mask += (u16)count * 10u;
	}
}

/* One summary per 16x8 origin cell. Each byte covers eight four-pixel
 * samples, enough for any 16-pixel body starting in that cell. The
 * first band can only hide the body with next-band rock. The following
 * band can hide it with either layer. Any uncertainty takes the full path. */
#define COVER ((u8 (*)[32])MEMORY_OCCLUSION_BASE)
static const u8 g_body_samples[8] = {
	15, 31, 30, 62, 60, 124, 120, 248
};

static void floor_init_cover(void) {

	u8 next[ASSET_CAVE_CAPACITY][2], both[ASSET_CAVE_CAPACITY][2];
	for (u8 block = 0; block < ASSET_CAVE_CAPACITY; ++block) {
		for (u8 half = 0; half < 2; ++half) {
			const u8 *p = ASSETS->cave_occlusion[block] + half * 16u;
			u8 same_bits = 0, next_bits = 0;
			for (u8 i = 0; i < 8; ++i) {
				same_bits |= *p++;
				next_bits |= *p++;
			}
			next[block][half] = next_bits;
			both[block][half] = same_bits | next_bits;
		}
	}
	for (u8 y = 0; y < 64; ++y) {
		u8 *dst = COVER[y];
		for (u8 x = 0; x < 16; ++x) {
			u8 bits = next[ASSETS->cave_map[y >> 1][x]][y & 1];
			if (y < 63)
				bits |= both[ASSETS->cave_map[(y + 1) >> 1][x]][(y + 1) & 1];
			dst[2*x] = bits;
			dst[2*x+1] = bits >> 4;
			if (x)
				dst[2*x-1] |= bits << 4;
		}
	}
}

void floor_init(void) {

	floor_init_cover();

	for (u16 y = 0; y < VIDEO_PLAYFIELD_HEIGHT; ++y)
		floor_draw_span(y, 0, 0);
}

/* Expand four/five terrain samples to pixel-pair masks. Separate
 * phase tables avoid per-row 16-bit shifts in the hot path.
 */
static const u8 g_expand_mask[2][32] = {
	{
		0x00u, 0x03u, 0x0Cu, 0x0Fu, 0x30u, 0x33u, 0x3Cu, 0x3Fu,
		0xC0u, 0xC3u, 0xCCu, 0xCFu, 0xF0u, 0xF3u, 0xFCu, 0xFFu,
		0x00u, 0x03u, 0x0Cu, 0x0Fu, 0x30u, 0x33u, 0x3Cu, 0x3Fu,
		0xC0u, 0xC3u, 0xCCu, 0xCFu, 0xF0u, 0xF3u, 0xFCu, 0xFFu,
	},
	{
		0x00u, 0x01u, 0x06u, 0x07u, 0x18u, 0x19u, 0x1Eu, 0x1Fu,
		0x60u, 0x61u, 0x66u, 0x67u, 0x78u, 0x79u, 0x7Eu, 0x7Fu,
		0x80u, 0x81u, 0x86u, 0x87u, 0x98u, 0x99u, 0x9Eu, 0x9Fu,
		0xE0u, 0xE1u, 0xE6u, 0xE7u, 0xF8u, 0xF9u, 0xFEu, 0xFFu,
	},
};

#ifdef __SDCC
/* Foreground-only inputs. A non-crossing row may reuse the left
 * block on the right because no right-hand sample reaches the body. */
const u8 * volatile g_mask_left;
const u8 * volatile g_mask_right;
const u8 * volatile g_mask_expand;
u8 * volatile g_mask_out;
volatile u8 g_mask_count, g_mask_shift, g_mask_same;

static void floor_mask_rows(void) __naked {
	__asm
		push ix
		ld ix, (_g_mask_out)
		ld hl, (_g_mask_left)
		ld de, (_g_mask_right)
	 nm2gx_mask_row:
		/* Form the 16 terrain samples in C:A. Merge both depth
		 * layers only for rows below the first band. */
		ld a, (_g_mask_same)
		or a
		jr z, nm2gx_next_only
		ld a, (de)
		ld c, a
		inc de
		ld a, (de)
		or c
		ld c, a
		ld a, (hl)
		inc hl
		or (hl)
		jr nm2gx_samples
	 nm2gx_next_only:
		inc de
		ld a, (de)
		ld c, a
		inc hl
		ld a, (hl)
	 nm2gx_samples:
		inc de
		inc hl
		push hl
		ld hl, #_g_mask_shift
		ld b, (hl)
		inc b
		jr nm2gx_shift_test
	 nm2gx_shift_pair:
		srl c
		rra
	 nm2gx_shift_test:
		djnz nm2gx_shift_pair
		and #31
		ld c, a
		/* B is zero after DJNZ. */
		ld hl, (_g_mask_expand)
		add hl, bc
		ld a, (hl)
		ld 0(ix), a
		inc ix
		pop hl
		ld a, (_g_mask_count)
		dec a
		ld (_g_mask_count), a
		jr nz, nm2gx_mask_row
		pop ix
		ret
	__endasm;
}
#endif

/* A batch never crosses an eight-line depth band (and therefore
 * never crosses a 16-line graphics block). Resolve block addresses
 * once, then advance source pointers two bytes per scanline.
 */
static void floor_mask_band(u16 y, u8 col, u8 count, u8 shift,
		u8 crosses_block, u8 include_same, const u8 *expand, u8 *rows) {

	const u8 *map = ASSETS->cave_map[y >> 4] + col;
	u8 offset = (y & 15u) << 1;
	const u8 *left = ASSETS->cave_occlusion[map[0]] + offset;

#ifdef __SDCC
	g_mask_left = left;
	g_mask_right = crosses_block ? ASSETS->cave_occlusion[map[1]] + offset : left;
	g_mask_out = rows;
	g_mask_expand = expand;
	g_mask_count = count;
	g_mask_shift = shift;
	g_mask_same = include_same;
	floor_mask_rows();
#else
	if (crosses_block) {
		const u8 *right = ASSETS->cave_occlusion[map[1]] + offset;
		u8 right_shift = 8u - shift;

		do {
			u8 a = left[1];
			u8 b = right[1];
			if (include_same) {
				a |= left[0];
				b |= right[0];
			}
			u8 samples = (a >> shift) | (b << right_shift);
			*rows++ = expand[samples & 31u];
			left += 2;
			right += 2;
		} while (--count);
	} else {
		do {
			u8 a = left[1];
			if (include_same)
				a |= left[0];
			*rows++ = expand[(a >> shift) & 31u];
			left += 2;
		} while (--count);
	}
#endif
}

void floor_lower_occlusion(u16 world_x, u16 lower_y, u8 *rows) {

	if (!(COVER[lower_y >> 3][world_x >> 4] & g_body_samples[(world_x >> 1) & 7u])) {
		rows[0] = rows[1] = rows[2] = rows[3] = 0;
		rows[4] = rows[5] = rows[6] = rows[7] = 0;
		return;
	}

	u8 col = world_x >> 5;
	u8 shift = (world_x >> 2) & 7u;
	u8 phase = (world_x & 2u) >> 1;
	u8 crosses_block = shift + 4u + phase > 8u;
	u8 first_count = 8u - (lower_y & 7u);
	const u8 *expand = g_expand_mask[phase];

	/* If the feet end on raster 7, only next-band rock can
	 * occlude. Otherwise the first band uses next-band rock,
	 * the second uses next-band OR same-band rock.
	 */
	floor_mask_band(lower_y, col, first_count, shift, crosses_block,
		0, expand, rows);
	if (first_count != 8u)
		floor_mask_band(lower_y + first_count, col, 8u - first_count,
			shift, crosses_block, 1, expand, rows + first_count);
}
