#include "lib/player.h"
#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/floor.h"
#include "lib/assets.h"
#include "lib/collision.h"
#include "lib/scroll.h"

/* The upper and lower eight scanlines of one 16x16 ASIC pattern are
 * independently replaceable. Eight facings and three leg poses use
 * 1408 bytes, rather than sixteen full 256-byte patterns (4096).
 */
#define PLAYER_HALF_BYTES ASSET_PLAYER_HALF_BYTES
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

static u8 g_facing;
static u8 g_body;
static u8 g_walk_ticks;
static u8 g_body_masks[8];
static u8 g_next_masks[8];
static u16 g_mask_x, g_mask_y;
static u8 g_mask_valid;
static u16 g_world_x, g_world_y;
static u16 g_sprite_x, g_sprite_y;
static const u8 g_clear_row[16] = {0};

/* Four pair-keep values per mask nibble; two table lookups mask
 * a complete row. No scratch buffer or eight per-pair branches.
 */
static const u8 g_keep_pair[16][4] = {
	{0xFFu, 0xFFu, 0xFFu, 0xFFu},
	{0x00u, 0xFFu, 0xFFu, 0xFFu},
	{0xFFu, 0x00u, 0xFFu, 0xFFu},
	{0x00u, 0x00u, 0xFFu, 0xFFu},
	{0xFFu, 0xFFu, 0x00u, 0xFFu},
	{0x00u, 0xFFu, 0x00u, 0xFFu},
	{0xFFu, 0x00u, 0x00u, 0xFFu},
	{0x00u, 0x00u, 0x00u, 0xFFu},
	{0xFFu, 0xFFu, 0xFFu, 0x00u},
	{0x00u, 0xFFu, 0xFFu, 0x00u},
	{0xFFu, 0x00u, 0xFFu, 0x00u},
	{0x00u, 0x00u, 0xFFu, 0x00u},
	{0xFFu, 0xFFu, 0x00u, 0x00u},
	{0x00u, 0xFFu, 0x00u, 0x00u},
	{0xFFu, 0x00u, 0x00u, 0x00u},
	{0x00u, 0x00u, 0x00u, 0x00u},
};

static void player_masked_row(volatile u8 *dst, const u8 *src, u8 mask) {

	const u8 *lo = g_keep_pair[mask & 15u];
	const u8 *hi = g_keep_pair[mask >> 4];

	/* Unrolled byte writes; each pair uses the same keep value.
	 * Destination is the actual mapped ASIC sprite pattern RAM.
	 */
	dst[0] = src[0] & lo[0];
	dst[1] = src[1] & lo[0];
	dst[2] = src[2] & lo[1];
	dst[3] = src[3] & lo[1];
	dst[4] = src[4] & lo[2];
	dst[5] = src[5] & lo[2];
	dst[6] = src[6] & lo[3];
	dst[7] = src[7] & lo[3];
	dst[8] = src[8] & hi[0];
	dst[9] = src[9] & hi[0];
	dst[10] = src[10] & hi[1];
	dst[11] = src[11] & hi[1];
	dst[12] = src[12] & hi[2];
	dst[13] = src[13] & hi[2];
	dst[14] = src[14] & hi[3];
	dst[15] = src[15] & hi[3];
}


static void player_set_head(u8 facing) {

	cpct_memcpy((void *)ASIC_SPRITE_PATTERN, ASSETS->player_heads[facing], PLAYER_HALF_BYTES);
	g_facing = facing;
}

static void player_set_body(u8 body, const u8 *hidden) {

	u8 changed = body != g_body;
	u8 any_hidden = 0;
	u8 dirty = 0;
	u8 bit = 1;

	for (u8 row = 0; row < 8u; ++row) {
		u8 mask = hidden[row];
		any_hidden |= mask;
		if (mask != g_body_masks[row] || (changed && mask != 0xFFu))
			dirty |= bit;
		bit <<= 1;
	}

	if (!dirty)
		goto done;

	if (!any_hidden) {
		/* Fast path for a completely visible body. */
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + PLAYER_HALF_BYTES),
			ASSETS->player_bodies[body], PLAYER_HALF_BYTES);
	} else {
		bit = 1;

		for (u8 row = 0; row < 8u; ++row) {
			if (dirty & bit) {
				u8 offset = row << 4;
				u8 mask = hidden[row];
				const u8 *src = ASSETS->player_bodies[body] + offset;

				volatile u8 *dst = ASIC_SPRITE_PATTERN + PLAYER_HALF_BYTES + offset;

				if (mask && mask != 0xFFu) {
					player_masked_row(dst, src, mask);
				} else {
					cpct_memcpy((void *)dst, mask ? g_clear_row : src, 16u);
				}
			}
			bit <<= 1;
		}
	}

done:
	g_body = body;
	for (u8 row = 0; row < 8u; ++row)
		g_body_masks[row] = hidden[row];
}

/* Hardware X uses Mode 2 pixel units, regardless of screen mode.
 * X magnification 2 and Y magnification 1 match Mode 1 graphics.
 * The CRTC starts at coordinate 0, with the first word masked.
 */
#define PLAYER_SPRITE_MAG 0x09u

/* Sprite position is refreshed at the published game boundary, in the
 * same foreground phase as the sprite pattern. Do not write coordinates
 * during the preceding expensive background edge preparation. */
static void player_place(u16 feet_x, u16 feet_y) {

	u16 x = (feet_x - 8u) * 2u;
	u16 y = VIDEO_PLAYFIELD_Y + feet_y - 15u;

	if (x != g_sprite_x) {
		ASIC_SPRITE_ATTR[0] = (u8)x;
		ASIC_SPRITE_ATTR[1] = (u8)(x >> 8);
		g_sprite_x = x;
	}
	if (y != g_sprite_y) {
		ASIC_SPRITE_ATTR[2] = (u8)y;
		ASIC_SPRITE_ATTR[3] = (u8)(y >> 8);
		g_sprite_y = y;
	}
}

void player_init(void) {

	/* Slot 0 stays hidden until the complete image is installed.
	 * Sprite palette is independent of the four background inks.
	 */
	ASIC_SPRITE_ATTR[ASIC_SPRITE_MAG_OFFSET] = 0;
	player_set_head(PLAYER_SOUTH);
	/* Force initial full upload regardless of zero-initialised state. */
	g_body = 0xFFu;
	for (u8 row = 0; row < 8u; ++row) {
		g_body_masks[row] = 0;
		g_next_masks[row] = 0;
	}
	g_mask_valid = 0;
	player_set_body(PLAYER_IDLE, g_next_masks);
	g_walk_ticks = 0;

	ASIC_SPRITE_PALETTE[0] = cpctm_asicColor(1, 1, 2);
	ASIC_SPRITE_PALETTE[1] = cpctm_asicColor(3, 8, 10);
	ASIC_SPRITE_PALETTE[2] = cpctm_asicColor(15, 11, 7);
	ASIC_SPRITE_PALETTE[3] = cpctm_asicColor(13, 15, 15);

	g_world_x = PLAYER_FEET_X;
	g_world_y = PLAYER_FEET_Y;
	g_sprite_x = 0xFFFFu;
	g_sprite_y = 0xFFFFu;
	player_place(PLAYER_FEET_X, PLAYER_FEET_Y);
	ASIC_SPRITE_ATTR[ASIC_SPRITE_MAG_OFFSET] = PLAYER_SPRITE_MAG;
}


void player_update(u8 movement, u16 world_x, u16 world_y) {

	u8 body = g_body;

	if (!movement) {
		g_walk_ticks = 0;
		body = PLAYER_IDLE;
	} else {
		u8 facing = g_facing_by_movement[movement & 15u];
		if (facing != g_facing)
			player_set_head(facing);

		/* Five game updates per walking pose. */
		if (body == PLAYER_IDLE) {
			body = PLAYER_STEP_A;
			g_walk_ticks = 0;
		} else if (++g_walk_ticks >= PLAYER_WALK_TICKS) {
			body = body == PLAYER_STEP_A ? PLAYER_STEP_B : PLAYER_STEP_A;
			g_walk_ticks = 0;
		}
	}

	/* Current committed world feet, not the movement being prepared.
	 * The lower eight rows are the only ones masked in this trial.
	 */
	const u8 *hidden = g_body_masks;
	if (!g_mask_valid || world_x != g_mask_x || world_y != g_mask_y) {
		floor_lower_occlusion(
			world_x - 8u, world_y - 7u,
			g_next_masks);
		hidden = g_next_masks;
		g_mask_x = world_x;
		g_mask_y = world_y;
		g_mask_valid = 1;
	}
	player_set_body(body, hidden);
}

u8 player_step(u8 request, u16 camera_x, u16 camera_y) {

	/* The camera has committed the previous prepared step. Show the
	 * matching actor position before computing the next step. */
	player_place(g_world_x - camera_x, g_world_y - camera_y);

	u8 movement = collision_resolve(request, g_world_x, g_world_y);
	player_update(movement, g_world_x, g_world_y);

	if (movement & SCROLL_LEFT)
		g_world_x -= SCROLL_STEP;
	else if (movement & SCROLL_RIGHT)
		g_world_x += SCROLL_STEP;
	if (movement & SCROLL_UP)
		g_world_y -= SCROLL_STEP;
	else if (movement & SCROLL_DOWN)
		g_world_y += SCROLL_STEP;

	/* Aim for the usual centre, but let scroll_follow clamp the camera
	 * independently. The player can walk freely within the visible
	 * world when either camera axis has reached its travel limit. */
	u16 target_x = g_world_x > PLAYER_FEET_X ? g_world_x - PLAYER_FEET_X : 0;
	u16 target_y = g_world_y > PLAYER_FEET_Y ? g_world_y - PLAYER_FEET_Y : 0;
	return scroll_follow(target_x, target_y);
}

void player_get_position(u16 *x, u16 *y) {

	*x = g_world_x;
	*y = g_world_y;
}
