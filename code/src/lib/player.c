#include "lib/player.h"
#include "lib/hardware.h"
#include "lib/floor.h"
#include "lib/assets.h"
#include "lib/collision.h"
#include "lib/scroll.h"

#include "lib/actors.h"

#define PLAYER g_actors[0]
#define PLAYER_WALK_TICKS 5u
#define PLAYER_SOUTH 4u
#define PLAYER_IDLE 0u
#define PLAYER_STEP_A 1u
#define PLAYER_STEP_B 2u

/* Index by movement mask. Opposite directions are removed by scroll. */
static const u8 g_facing_by_movement[16] = {
	4, 6, 2, 4, 0, 7, 1, 0,
	4, 5, 3, 4, 4, 6, 2, 4
};

static u8 g_body;
static u8 g_walk_ticks;

void player_init(void) {

	PLAYER.head = ASSETS->player_heads[PLAYER_SOUTH];
	PLAYER.body = ASSETS->player_bodies[PLAYER_IDLE];
	g_body = PLAYER_IDLE;
	g_walk_ticks = 0;

	ASIC_SPRITE_PALETTE[0] = cpctm_asicColor(1, 1, 2);
	ASIC_SPRITE_PALETTE[1] = cpctm_asicColor(3, 8, 10);
	ASIC_SPRITE_PALETTE[2] = cpctm_asicColor(15, 11, 7);
	ASIC_SPRITE_PALETTE[3] = cpctm_asicColor(13, 15, 15);

	PLAYER.world_x = PLAYER_FEET_X;
	PLAYER.world_y = PLAYER_FEET_Y;
	floor_lower_occlusion(PLAYER.world_x - 8u, PLAYER.world_y - 7u, PLAYER.mask);
}

static void player_update(u8 movement) {
	u8 body = g_body;

	if (!movement) {
		g_walk_ticks = 0;
		body = PLAYER_IDLE;
	} else {
		u8 facing = g_facing_by_movement[movement & 15u];
		PLAYER.head = ASSETS->player_heads[facing];

		/* Five game updates per walking pose. */
		if (body == PLAYER_IDLE) {
			body = PLAYER_STEP_A;
			g_walk_ticks = 0;
		} else if (++g_walk_ticks >= PLAYER_WALK_TICKS) {
			body = body == PLAYER_STEP_A ? PLAYER_STEP_B : PLAYER_STEP_A;
			g_walk_ticks = 0;
		}
	}

	g_body = body;
	PLAYER.body = ASSETS->player_bodies[body];
	if (movement)
		floor_lower_occlusion(PLAYER.world_x - 8u, PLAYER.world_y - 7u, PLAYER.mask);
}

u8 player_step(u8 request) {

	u8 movement = collision_resolve(request, PLAYER.world_x, PLAYER.world_y);
	if (movement & SCROLL_LEFT)
		PLAYER.world_x -= SCROLL_STEP;
	else if (movement & SCROLL_RIGHT)
		PLAYER.world_x += SCROLL_STEP;
	if (movement & SCROLL_UP)
		PLAYER.world_y -= SCROLL_STEP;
	else if (movement & SCROLL_DOWN)
		PLAYER.world_y += SCROLL_STEP;

	player_update(movement);

	/* Aim for the usual centre, but let scroll_follow clamp the camera
	 * independently. The player can walk freely within the visible
	 * world when either camera axis has reached its travel limit. */
	u16 target_x = PLAYER.world_x > PLAYER_FEET_X ? PLAYER.world_x - PLAYER_FEET_X : 0;
	u16 target_y = PLAYER.world_y > PLAYER_FEET_Y ? PLAYER.world_y - PLAYER_FEET_Y : 0;
	return scroll_follow(target_x, target_y);
}

void player_get_position(u16 *x, u16 *y) {

	*x = PLAYER.world_x;
	*y = PLAYER.world_y;
}
