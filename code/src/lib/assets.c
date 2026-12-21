#include "lib/assets.h"

/* The compiler emits const data from this translation unit into a
 * separate linker area. Code stays in _CODE. At startup, the payload
 * is in physical RAM under the not-yet-connected ASIC page.
 */
#ifdef __SDCC
#pragma constseg ASSET_LOAD
#endif
#include "cave_data.h"
#include "player_data.h"
#include "enemy_data.h"

#if CAVE_BLOCK_COUNT > ASSET_CAVE_CAPACITY
#error The generated cave exceeds the reserved block capacity.
#endif

void assets_init(void) {

	/* Use sizeof the generated arrays, not the spare destination
	 * capacity. These are disjoint source/destination ranges.
	 */
	cpct_memcpy(ASSETS->cave_map, g_cave_map, sizeof(g_cave_map));
	cpct_memcpy(ASSETS->cave_blocks, g_cave_blocks, sizeof(g_cave_blocks));
	cpct_memcpy(ASSETS->cave_occlusion, g_cave_occlusion, sizeof(g_cave_occlusion));
	cpct_memcpy(ASSETS->player_heads, g_player_heads, sizeof(g_player_heads));
	cpct_memcpy(ASSETS->player_bodies, g_player_bodies, sizeof(g_player_bodies));
	cpct_memcpy(ASSETS->cave_walkable, g_cave_walkable, sizeof(g_cave_walkable));
	cpct_memcpy(ASSETS->enemy_heads, g_enemy_heads, sizeof(g_enemy_heads));
	cpct_memcpy(ASSETS->enemy_body, g_enemy_body, sizeof(g_enemy_body));
}
