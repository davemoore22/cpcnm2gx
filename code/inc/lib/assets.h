#pragma once

#include <cpctelera.h>
#include "lib/memory.h"

/* Fixed runtime allocation, with two spare block slots for the fixture.
 * Keep all members byte arrays so no padding/alignment is required.
 */
#define ASSET_CAVE_CAPACITY 32u
#define ASSET_PLAYER_HALF_BYTES 128u
#define ASSET_ENEMY_HALF_BYTES 128u

typedef struct {
	u8 cave_map[32][16];
	u8 cave_blocks[ASSET_CAVE_CAPACITY][128];
	u8 cave_occlusion[ASSET_CAVE_CAPACITY][32];
	u8 player_heads[8][ASSET_PLAYER_HALF_BYTES];
	u8 player_bodies[3][ASSET_PLAYER_HALF_BYTES];
	u8 cave_walkable[32][4];
	u8 enemy_heads[8][ASSET_ENEMY_HALF_BYTES];
	u8 enemy_body[ASSET_ENEMY_HALF_BYTES];
} asset_memory_t;

#define ASSETS ((asset_memory_t *)MEMORY_ASSET_BASE)

typedef char asset_memory_fits[
	(sizeof(asset_memory_t) <= MEMORY_ASSET_LIMIT - MEMORY_ASSET_BASE) ? 1 : -1];

/* Copy the linked disk payload before the ASIC page is connected.
 * This is a one-shot startup operation, not a per-frame bank switch.
 */
void assets_init(void);
