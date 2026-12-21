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

u8 collision_walkable(u16 x, u16 y) {

	if (x >= FLOOR_WORLD_WIDTH || y >= FLOOR_WORLD_HEIGHT)
		return 0;

	/* Signed intermediates are required near the projected world edges.
	 * After validation, unsigned shifts give the logical cell bounds. */
	int u = (int)x + 2 * (int)y - 254;
	int v = 258 - (int)x + 2 * (int)y;

	if (u < COLLISION_RADIUS || v < COLLISION_RADIUS ||
		u >= COLLISION_GRID_SCALED - COLLISION_RADIUS ||
		v >= COLLISION_GRID_SCALED - COLLISION_RADIUS)
		return 0;

	u8 u0 = (u16)(u - COLLISION_RADIUS) >> 5;
	u8 u1 = (u16)(u + COLLISION_RADIUS) >> 5;
	u8 v0 = (u16)(v - COLLISION_RADIUS) >> 5;
	u8 v1 = (u16)(v + COLLISION_RADIUS) >> 5;

	/* A footprint can overlap at most two cells on either logical axis.
	 * Only read additional cells when a boundary actually crosses it. */
	if (!collision_tile_walkable(u0, v0))
		return 0;
	if (u1 != u0 && !collision_tile_walkable(u1, v0))
		return 0;
	if (v1 != v0) {
		if (!collision_tile_walkable(u0, v1))
			return 0;
		if (u1 != u0 && !collision_tile_walkable(u1, v1))
			return 0;
	}

	return 1;
}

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
