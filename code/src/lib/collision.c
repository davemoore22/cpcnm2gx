#include "lib/collision.h"
#include "lib/assets.h"
#include "lib/floor.h"
#include "lib/scroll.h"

/* build_cave.py projects 32x32 logical cells to 32x16 diamonds.
 * Floor centres are (256 + 16*(u-v), 7 + 8*(u+v)).
 * The seven-line offset is the centre of the source floor diamond.
 *
 * Inverse projection scaled by 32, biased by half a cell:
 *   U = x - 256 + 2*(y-7) + 16
 *   V = 256 - x + 2*(y-7) + 16
 * Tile indices are U/32 and V/32 (floor division).
 * A radius of four scaled units makes an 8x4 projected foot diamond.
 */
#define COLLISION_RADIUS 4
#define COLLISION_GRID_SIZE 32u
#define COLLISION_GRID_SCALED 1024

static const u8 g_tile_bit[8] = {1, 2, 4, 8, 16, 32, 64, 128};

u8 collision_tile_walkable(u8 u, u8 v) {

	if (u >= COLLISION_GRID_SIZE || v >= COLLISION_GRID_SIZE)
		return 0;

	return (ASSETS->cave_walkable[v][u >> 3] & g_tile_bit[u & 7u]) != 0;
}

/* Each cell stores the walkability of its 2x2 neighbourhood. A foot
 * overlaps the next cell when its low corner is in the last 8 units.
 * Precompute all four footprint shapes once for this static cave. */
#define FOOTPRINTS ((u8 (*)[32])MEMORY_COLLISION_BASE)

void collision_init(void) {

	for (u8 v = 0; v < 32; ++v) {
		for (u8 u = 0; u < 32; ++u) {
			u8 flags = 0;
			if (collision_tile_walkable(u, v)) {
				flags = 1;
				if (collision_tile_walkable(u + 1, v))
					flags |= 2;
				if (collision_tile_walkable(u, v + 1))
					flags |= 4;
				if (flags == 7 && collision_tile_walkable(u + 1, v + 1))
					flags |= 8;
			}
			FOOTPRINTS[v][u] = flags;
		}
	}
}

#ifdef __SDCC
#if MEMORY_COLLISION_BASE != 0xAC00 || COLLISION_RADIUS != 4 || COLLISION_GRID_SIZE != 32
#error Update the footprint lookup for this collision geometry
#endif
/* Called up to three times per moving actor. Keep both projected
 * coordinates in registers and use the aligned 32x32 table directly. */
u8 collision_walkable(u16 x, u16 y) __naked {
	(void)x;
	(void)y;
	__asm
		/* HL = x, DE = y. Reject either outside 0..511. */
		ld a, h
		or d
		cp #2
		jr nc, nm2gx_blocked
		ex de, hl
		add hl, hl
		ld bc, #254
		add hl, bc
		ld b, h
		ld c, l
		or a
		sbc hl, de
		ex de, hl
		add hl, bc
		dec h
		dec h
		/* HL = U - radius, DE = V - radius. */
		ld a, h
		or d
		cp #4
		jr nc, nm2gx_blocked

		/* Select bit 0,1,2,3 for no crossing, U, V, or both. */
		ld c, #1
		ld a, l
		and #31
		cp #24
		jr c, nm2gx_test_v
		inc c
	 nm2gx_test_v:
		ld a, e
		and #31
		cp #24
		jr c, nm2gx_lookup
		sla c
		sla c
	 nm2gx_lookup:
		/* Address = AC00h + (V & 03E0h) + (U >> 5). */
		add hl, hl
		add hl, hl
		add hl, hl
		ld a, e
		and #0xe0
		or h
		ld l, a
		ld a, d
		or #0xac
		ld h, a
		ld a, (hl)
		and c
		ret z
		ld a, #1
		ret
	 nm2gx_blocked:
		xor a
		ret
	__endasm;
}
#else
u8 collision_walkable(u16 x, u16 y) {

	if (x >= FLOOR_WORLD_WIDTH || y >= FLOOR_WORLD_HEIGHT)
		return 0;

	/* Unsigned subtraction rejects negative projected coordinates too. */
	u16 u = x + 2u * y - 254u - COLLISION_RADIUS;
	u16 v = 258u - x + 2u * y - COLLISION_RADIUS;
	if (u >= COLLISION_GRID_SCALED || v >= COLLISION_GRID_SCALED)
		return 0;

	u8 shape = (u & 31u) >= 32 - 2 * COLLISION_RADIUS ? 2 : 1;
	if ((v & 31u) >= 32 - 2 * COLLISION_RADIUS)
		shape <<= 2;
	return (FOOTPRINTS[v >> 5][u >> 5] & shape) != 0;
}
#endif

u8 collision_resolve(u8 movement, u16 x, u16 y) {

	u8 horizontal = movement & (SCROLL_LEFT | SCROLL_RIGHT);
	u8 vertical = movement & (SCROLL_UP | SCROLL_DOWN);

	if (!movement)
		return 0;

	u16 next_x = x;
	u16 next_y = y;

	if (horizontal == SCROLL_LEFT)
		next_x -= SCROLL_STEP;
	else if (horizontal == SCROLL_RIGHT)
		next_x += SCROLL_STEP;
	else
		horizontal = 0;

	if (vertical == SCROLL_UP)
		next_y -= SCROLL_STEP;
	else if (vertical == SCROLL_DOWN)
		next_y += SCROLL_STEP;
	else
		vertical = 0;

	/* Check both axis paths before accepting a diagonal. This prevents
	 * slipping through a rock corner. Prefer X if both single axes
	 * are clear but the diagonal destination is blocked. */
	if (horizontal && !collision_walkable(next_x, y))
		horizontal = 0;
	if (vertical && !collision_walkable(x, next_y))
		vertical = 0;

	if (horizontal && vertical && !collision_walkable(next_x, next_y))
		vertical = 0;

	return horizontal | vertical;
}
