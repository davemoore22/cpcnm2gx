#include "lib/enemy.h"
#include "lib/hardware.h"
#include "lib/collision.h"
#include "lib/scroll.h"
#include "lib/assets.h"
#include "lib/floor.h"

#include "lib/actors.h"

#define ENEMY_STOP_RADIUS 2
#define ENEMY_FEET_X 8u
#define ENEMIES (g_actors + 1)

typedef struct {
	u16 x, y;
	u8 facing;
} enemy_spawn_t;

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

static u8 g_move_phase;
static u8 g_opaque_pairs[8];

/* Same screen-space facing order as the player: N, NE, E, SE,
 * S, SW, W, NW. Indexed by the accepted collision movement mask. */
static const u8 g_facing_by_movement[16] = {
	4, 6, 2, 4, 0, 7, 1, 0,
	4, 5, 3, 4, 4, 6, 2, 4
};

/* Visibility is independent of the physical sprite slot. */
static void enemy_prepare_body(actor_t *e) {
	floor_lower_occlusion(e->world_x - ENEMY_FEET_X, e->world_y - 7u, e->mask);
	e->mask[0] &= g_opaque_pairs[0];
	e->mask[1] &= g_opaque_pairs[1];
	e->mask[2] &= g_opaque_pairs[2];
	e->mask[3] &= g_opaque_pairs[3];
	e->mask[4] &= g_opaque_pairs[4];
	e->mask[5] &= g_opaque_pairs[5];
	e->mask[6] &= g_opaque_pairs[6];
	e->mask[7] &= g_opaque_pairs[7];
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

	for (u8 i = 0; i < ENEMY_COUNT; ++i) {
		actor_t *e = &ENEMIES[i];
		e->world_x = g_spawns[i].x;
		e->world_y = g_spawns[i].y;
		e->head = ASSETS->enemy_heads[g_spawns[i].facing];
		e->body = ASSETS->enemy_body;
		enemy_prepare_body(e);
	}
	g_move_phase = 0;
}

void enemy_step(u16 target_x, u16 target_y) {

	/* Four alternating slots per 25 Hz tick: each moves two pixels
	 * every other tick, i.e. half the player's speed per axis.
	 * No hardware writes here; present at the next game boundary. */
	for (u8 i = g_move_phase; i < ENEMY_COUNT; i += 2u) {
		actor_t *e = &ENEMIES[i];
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
			e->head = ASSETS->enemy_heads[g_attack_slots[i].inward_facing];
			continue;
		}

		u8 movement = collision_resolve(request, e->world_x, e->world_y);

		/* Use accepted movement, including sliding. Preserve the
		 * previous facing if a wall prevents every requested step. */
		if (!movement)
			continue;
		e->head = ASSETS->enemy_heads[g_facing_by_movement[movement]];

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
