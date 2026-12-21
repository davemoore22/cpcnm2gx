#include "lib/enemy.h"
#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/collision.h"
#include "lib/scroll.h"
#include "lib/assets.h"
#include "lib/floor.h"

/* Surrounding test. Slots 1..8 are enemies, slot 0 is the
 * player. Slots 9..15 remain available for projectiles/effects. */
#define ENEMY_SIZE 16u
#define ENEMY_STOP_RADIUS 2
#define ENEMY_FEET_X 8u
#define ENEMY_FEET_Y 15u
#define ENEMY_MAG 0x09u

#if ENEMY_SLOT_FIRST + ENEMY_COUNT > ASIC_SPRITE_COUNT
#error Enemy slots exceed the hardware sprite budget
#endif

typedef struct {
	u16 x, y;
	u8 facing;
} enemy_spawn_t;

typedef struct {
	u16 world_x, world_y, screen_x;
	u8 screen_y, facing, visible, displayed_facing;
	u8 mask[8], displayed_mask[8], dirty_rows;
} enemy_state_t;

/* The original eight diagnostic positions, now expressed as world feet.
 * All eight positions are walkable in the current cave. */
static const enemy_spawn_t g_spawns[ENEMY_COUNT] = {
	{192, 103, 2}, {288, 103, 6},
	{206,  79, 2}, {248,  79, 6},
	{168, 127, 6}, {272, 127, 2},
	{208, 151, 6}, {290, 151, 2},
};

/* Eight assigned attack positions on a projected 48x24 ellipse.
 * The table is indexed by enemy slot, not by the player's facing.
 * Signed deltas let goals extend past the world edge without wrapping;
 * collision_resolve still rejects any illegal movement. */
typedef struct {
	signed char x, y;
	u8 inward_facing;
} enemy_attack_slot_t;

static const enemy_attack_slot_t g_attack_slots[ENEMY_COUNT] = {
	{-24,   0, 2}, {24,   0, 6},
	{-18,  -8, 3}, {18,  -8, 5},
	{-18,   8, 1}, {18,   8, 7},
	{  0, -12, 4}, { 0,  12, 0},
};

static enemy_state_t g_enemies[ENEMY_COUNT];
static u8 g_move_phase;
static u8 g_opaque_pairs[8];

/* Same screen-space facing order as the player: N, NE, E, SE,
 * S, SW, W, NW. Indexed by the accepted collision movement mask. */
static const u8 g_facing_by_movement[16] = {
	4, 6, 2, 4, 0, 7, 1, 0,
	4, 5, 3, 4, 4, 6, 2, 4
};

/* Prepare visibility for the new world position, outside the
 * display-sensitive sprite presentation phase. Camera motion alone
 * never changes the world-space occlusion mask. */
static void enemy_prepare_body(enemy_state_t *e) {

	floor_lower_occlusion(e->world_x - ENEMY_FEET_X,
		e->world_y - 7u, e->mask);

	u8 dirty = 0;
	u8 bit = 1;
	for (u8 row = 0; row < 8u; ++row) {
		/* Changes to already-transparent pairs need no upload. */
		e->mask[row] &= g_opaque_pairs[row];
		if (e->mask[row] != e->displayed_mask[row])
			dirty |= bit;
		bit <<= 1;
	}
	e->dirty_rows = dirty;
}

static void enemy_present_body(enemy_state_t *e, volatile u8 *dst) {

	u8 dirty = e->dirty_rows;
	const u8 *src = ASSETS->enemy_body;
	u8 row = 0;

	/* Only called for a visible slot with one or more dirty rows.
	 * Always restore from the original body, never from masked ASIC RAM. */
	do {
		if (dirty & 1u) {
			u8 mask = e->mask[row];
			if (mask)
				hardware_mask_sprite_row(dst, src, mask);
			else
				cpct_memcpy((void *)dst, src, 16u);
			e->displayed_mask[row] = mask;
		}
		++row;
		src += 16u;
		dst += 16u;
		dirty >>= 1;
	} while (dirty);

	e->dirty_rows = 0;
}

/* Present prepared world feet against the same committed camera. */
void enemy_present(u16 camera_x, u16 camera_y) {

	u16 left = camera_x + VIDEO_PLAYFIELD_X + ENEMY_FEET_X;
	u16 right = left + VIDEO_PLAYFIELD_WIDTH - ENEMY_SIZE;
	u16 top = camera_y + ENEMY_FEET_Y;
	u16 bottom = top + VIDEO_PLAYFIELD_HEIGHT - ENEMY_SIZE;

	enemy_state_t *e = g_enemies;
	volatile u8 *attr = ASIC_SPRITE_ATTR + ENEMY_SLOT_FIRST * ASIC_SPRITE_ATTR_STRIDE;

	for (u8 i = 0; i < ENEMY_COUNT; ++i) {

		/* For now, disable partially visible sprites rather than
		 * allow hardware graphics to overlap the guards or HUD. */
		if (e->world_x >= left && e->world_x <= right &&
			e->world_y >= top && e->world_y <= bottom) {

			u16 x = (e->world_x - camera_x - ENEMY_FEET_X) * 2u;
			u8 y = (u8)(VIDEO_PLAYFIELD_Y + e->world_y - camera_y - ENEMY_FEET_Y);

			if (x != e->screen_x) {
				attr[0] = (u8)x;
				attr[1] = (u8)(x >> 8);
				e->screen_x = x;
			}
			if (y != e->screen_y) {
				attr[2] = y;
				e->screen_y = y;
			}

			/* Upload only a changed head, before revealing a hidden slot.
			 * Off-screen turns require no ASIC pattern writes. */
			if (e->facing != e->displayed_facing) {
				cpct_memcpy((void *)(ASIC_SPRITE_PATTERN +
					((u16)(ENEMY_SLOT_FIRST + i) << 8)),
					ASSETS->enemy_heads[e->facing], ASSET_ENEMY_HALF_BYTES);
				e->displayed_facing = e->facing;
			}

			if (e->dirty_rows)
				enemy_present_body(e, ASIC_SPRITE_PATTERN +
					((u16)(ENEMY_SLOT_FIRST + i) << 8) + ASSET_ENEMY_HALF_BYTES);

			if (!e->visible) {
				attr[ASIC_SPRITE_MAG_OFFSET] = ENEMY_MAG;
				e->visible = 1;
			}
		} else if (e->visible) {
			attr[ASIC_SPRITE_MAG_OFFSET] = 0;
			e->visible = 0;
		}

		++e;
		attr += ASIC_SPRITE_ATTR_STRIDE;
	}
}

void enemy_init(void) {

	/* Palette register zero corresponds to sprite ink 1. */
	ASIC_SPRITE_PALETTE[4] = cpctm_asicColor(0, 0, 0);
	ASIC_SPRITE_PALETTE[5] = cpctm_asicColor(6, 4, 3);
	ASIC_SPRITE_PALETTE[6] = cpctm_asicColor(15, 12, 7);

	/* Derive non-transparent pairs once from the actual artwork.
	 * This remains correct when replacement art is supplied. */
	const u8 *src = ASSETS->enemy_body;
	for (u8 row = 0; row < 8u; ++row) {
		u8 pairs = 0;
		u8 bit = 1;
		for (u8 pair = 0; pair < 8u; ++pair) {
			if (src[0] || src[1])
				pairs |= bit;
			src += 2u;
			bit <<= 1;
		}
		g_opaque_pairs[row] = pairs;
	}

	/* Install complete initial patterns with slots disabled.
	 * Prepare initial occlusion before making any slot visible. */
	for (u8 i = 0; i < ENEMY_COUNT; ++i) {
		u8 slot = ENEMY_SLOT_FIRST + i;
		volatile u8 *attr = ASIC_SPRITE_ATTR + slot * ASIC_SPRITE_ATTR_STRIDE;

		attr[ASIC_SPRITE_MAG_OFFSET] = 0;
		attr[3] = 0; /* all displayed Y coordinates fit in a byte */
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + ((u16)slot << 8)),
			ASSETS->enemy_heads[g_spawns[i].facing], ASSET_ENEMY_HALF_BYTES);
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + ((u16)slot << 8) + ASSET_ENEMY_HALF_BYTES),
			ASSETS->enemy_body, ASSET_ENEMY_HALF_BYTES);

		g_enemies[i].world_x = g_spawns[i].x;
		g_enemies[i].world_y = g_spawns[i].y;
		g_enemies[i].facing = g_spawns[i].facing;
		g_enemies[i].displayed_facing = g_spawns[i].facing;
		g_enemies[i].screen_x = 0xFFFFu;
		g_enemies[i].screen_y = 0xFFu;
		g_enemies[i].visible = 0;
		for (u8 row = 0; row < 8u; ++row)
			g_enemies[i].displayed_mask[row] = 0;
		enemy_prepare_body(&g_enemies[i]);
	}

	g_move_phase = 0;
	enemy_present(0, 0);
}

void enemy_step(u16 target_x, u16 target_y) {

	/* Four alternating slots per 25 Hz tick: each moves two pixels
	 * every other tick, i.e. half the player's speed per axis.
	 * No hardware writes here; present at the next game boundary. */
	for (u8 i = g_move_phase; i < ENEMY_COUNT; i += 2u) {
		enemy_state_t *e = &g_enemies[i];
		u8 request = 0;

		/* Aim for an assigned position around the player, not directly
		 * at the player. Signed differences are safe at the world edges
		 * and remain well within a 16-bit int for this 512x512 map. */
		int dx = (int)target_x - (int)e->world_x + g_attack_slots[i].x;
		int dy = (int)target_y - (int)e->world_y + g_attack_slots[i].y;

		if (dx < -ENEMY_STOP_RADIUS)
			request = SCROLL_LEFT;
		else if (dx > ENEMY_STOP_RADIUS)
			request = SCROLL_RIGHT;
		if (dy < -ENEMY_STOP_RADIUS)
			request |= SCROLL_UP;
		else if (dy > ENEMY_STOP_RADIUS)
			request |= SCROLL_DOWN;

		if (!request) {
			/* Settled at this slot: aim inward, without angle maths. */
			e->facing = g_attack_slots[i].inward_facing;
			continue;
		}

		u8 movement = collision_resolve(request, e->world_x, e->world_y);

		/* Use accepted movement, including sliding. Preserve the
		 * previous facing if a wall prevents every requested step. */
		if (!movement)
			continue;
		e->facing = g_facing_by_movement[movement];

		if (movement & SCROLL_LEFT)
			e->world_x -= SCROLL_STEP;
		else if (movement & SCROLL_RIGHT)
			e->world_x += SCROLL_STEP;

		if (movement & SCROLL_UP)
			e->world_y -= SCROLL_STEP;
		else if (movement & SCROLL_DOWN)
			e->world_y += SCROLL_STEP;

		enemy_prepare_body(e);
	}

	g_move_phase ^= 1u;
}
