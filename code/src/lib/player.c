#include "lib/player.h"
#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/floor.h"

/* The upper and lower eight scanlines of one 16x16 ASIC pattern are
 * independently replaceable. Eight facings and three leg poses use
 * 1408 bytes, rather than sixteen full 256-byte patterns (4096).
 */
#define PLAYER_HALF_BYTES 128u
#define PLAYER_WALK_TICKS 5u
#define PLAYER_SOUTH 4u
#define PLAYER_IDLE 0u
#define PLAYER_STEP_A 1u
#define PLAYER_STEP_B 2u

static const u8 g_player_heads[8][PLAYER_HALF_BYTES] = {
	{ /* N */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 4, 4, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 4, 4, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* NE */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 3, 3, 4, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 3, 3, 4, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 3, 4, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* E */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 3, 3, 3, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 3, 4, 4, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 3, 3, 3, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* SE */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 3, 3, 3, 3, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 3, 4, 4, 3, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 3, 3, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* S */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 3, 3, 3, 3, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 1, 3, 4, 4, 3, 1, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* SW */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 3, 3, 3, 3, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 3, 4, 4, 3, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 3, 3, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* W */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 3, 3, 3, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 4, 4, 3, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 3, 3, 3, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
	{ /* NW */
		0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 4, 3, 3, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 4, 3, 3, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 4, 3, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	},
};

static const u8 g_player_bodies[3][PLAYER_HALF_BYTES] = {
	{
		0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0,
		0, 0, 1, 2, 2, 2, 2, 4, 4, 2, 2, 2, 2, 1, 0, 0,
		0, 0, 1, 1, 2, 1, 2, 4, 4, 2, 1, 2, 1, 1, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 1, 1, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 1, 2, 1, 0, 0, 1, 2, 1, 1, 0, 0, 0,
		0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0,
	},
	{
		0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0,
		0, 0, 1, 2, 2, 2, 2, 4, 4, 2, 2, 2, 2, 1, 0, 0,
		0, 0, 0, 1, 2, 1, 2, 4, 4, 2, 1, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 1, 2, 1, 1, 0, 0, 0, 0,
		0, 0, 0, 1, 1, 2, 2, 1, 0, 0, 1, 1, 0, 0, 0, 0,
		0, 0, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	},
	{
		0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0,
		0, 0, 1, 2, 2, 2, 2, 4, 4, 2, 2, 2, 2, 1, 0, 0,
		0, 0, 0, 1, 2, 1, 2, 4, 4, 2, 1, 2, 1, 0, 0, 0,
		0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 1, 0, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 1, 2, 1, 2, 2, 2, 1, 0, 0, 0, 0,
		0, 0, 0, 0, 1, 1, 0, 0, 1, 2, 2, 1, 1, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 0, 0,
	},
};

/* Index by movement mask. Opposite directions are removed by scroll. */
static const u8 g_facing_by_movement[16] = {
	4, 6, 2, 4, 0, 7, 1, 0,
	4, 5, 3, 4, 4, 6, 2, 4
};

static u8 g_facing;
static u8 g_body;
static u8 g_walk_ticks;
static u8 g_body_mask;
static u16 g_mask_x, g_mask_y;
static u8 g_mask_valid;
static const u8 g_clear_row[16] = {0};

static void player_set_head(u8 facing) {

	cpct_memcpy((void *)ASIC_SPRITE_PATTERN, g_player_heads[facing], PLAYER_HALF_BYTES);
	g_facing = facing;
}

static void player_set_body(u8 body, u8 hidden) {

	u8 changed = g_body_mask ^ hidden;

	if (body != g_body)
		changed |= (u8)~hidden;

	if (!changed)
		goto done;

	if (!hidden) {
		/* Fast path: visible whole body. */
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + PLAYER_HALF_BYTES),
			g_player_bodies[body], PLAYER_HALF_BYTES);
	} else {
		/* Upload only changed rows. Hidden rows are actual pen-zero
		 * transparency, not a palette colour substitution. */
		u8 bit = 1;
		for (u8 row = 0; row < 8u; ++row) {
			if (changed & bit) {
				u8 offset = row << 4;
				const u8 *src = (hidden & bit) ? g_clear_row :
					g_player_bodies[body] + offset;
				cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + PLAYER_HALF_BYTES + offset),
					src, 16u);
			}
			bit <<= 1;
		}
	}

done:
	g_body = body;
	g_body_mask = hidden;
}

/* Hardware X uses Mode 2 pixel units, regardless of screen mode.
 * X magnification 2 and Y magnification 1 match Mode 1 graphics.
 * The CRTC starts at coordinate 0, with the first word masked.
 */
#define PLAYER_SPRITE_X ((VIDEO_PLAYFIELD_X + VIDEO_PLAYFIELD_WIDTH / 2u - 8u) * 2u)
#define PLAYER_SPRITE_Y (VIDEO_PLAYFIELD_Y + VIDEO_PLAYFIELD_HEIGHT / 2u - 8u)
#define PLAYER_SPRITE_MAG 0x09u

void player_init(void) {

	/* Slot 0 stays hidden until the complete image is installed.
	 * Sprite palette is independent of the four background inks.
	 */
	ASIC_SPRITE_ATTR[ASIC_SPRITE_MAG_OFFSET] = 0;
	player_set_head(PLAYER_SOUTH);
	/* Force initial full upload regardless of zero-initialised state. */
	g_body = 0xFFu;
	g_body_mask = 0;
	g_mask_valid = 0;
	player_set_body(PLAYER_IDLE, 0);
	g_walk_ticks = 0;

	ASIC_SPRITE_PALETTE[0] = cpctm_asicColor(1, 1, 2);
	ASIC_SPRITE_PALETTE[1] = cpctm_asicColor(3, 8, 10);
	ASIC_SPRITE_PALETTE[2] = cpctm_asicColor(15, 11, 7);
	ASIC_SPRITE_PALETTE[3] = cpctm_asicColor(13, 15, 15);

	ASIC_SPRITE_ATTR[0] = (u8)PLAYER_SPRITE_X;
	ASIC_SPRITE_ATTR[1] = (u8)(PLAYER_SPRITE_X >> 8);
	ASIC_SPRITE_ATTR[2] = (u8)PLAYER_SPRITE_Y;
	ASIC_SPRITE_ATTR[3] = (u8)(PLAYER_SPRITE_Y >> 8);
	ASIC_SPRITE_ATTR[ASIC_SPRITE_MAG_OFFSET] = PLAYER_SPRITE_MAG;
}


void player_update(u8 movement, u16 camera_x, u16 camera_y) {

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

	/* Current committed camera, not the movement being prepared.
	 * The lower eight rows are the only ones masked in this trial.
	 */
	u8 hidden = g_body_mask;
	if (!g_mask_valid || camera_x != g_mask_x || camera_y != g_mask_y) {
		hidden = floor_lower_occlusion(
			camera_x + PLAYER_SPRITE_X / 2u + 8u,
			camera_y + PLAYER_SPRITE_Y - VIDEO_PLAYFIELD_Y + 8u);
		g_mask_x = camera_x;
		g_mask_y = camera_y;
		g_mask_valid = 1;
	}
	player_set_body(body, hidden);
}
