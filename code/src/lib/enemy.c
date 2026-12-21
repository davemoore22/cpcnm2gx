#include "lib/enemy.h"
#include "lib/hardware.h"
#include "lib/video.h"

/* The same diagnostic creature and patrol, now in ASIC slot 1.
 * Slot 0 remains the player. World coordinates describe the top left. */
#define ENEMY_SLOT 1u
#define ENEMY_SIZE 16u
#define ENEMY_X_MIN 184u
#define ENEMY_X_MAX 248u
#define ENEMY_Y 88u
#define ENEMY_STEP 2u
#define ENEMY_MAG 0x09u
#define ENEMY_ATTR (ASIC_SPRITE_ATTR + ENEMY_SLOT * ASIC_SPRITE_ATTR_STRIDE)
#define ENEMY_PATTERN (ASIC_SPRITE_PATTERN + ENEMY_SLOT * 256u)

static u16 g_enemy_x;
static u8 g_enemy_left;
static u16 g_screen_x, g_screen_y;
static u8 g_visible;

/* The shared sprite palette uses indices 1-4 for the player.
 * Enemy indices 5-7 are opaque outline, shade and gold highlight.
 * Zero is transparent, including the corners of the pattern. */
static const u8 g_enemy_pattern[ENEMY_SIZE][ENEMY_SIZE] = {
	{0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0},
	{0, 0, 0, 5, 7, 5, 0, 0, 0, 0, 5, 7, 5, 0, 0, 0},
	{0, 0, 0, 5, 7, 7, 5, 5, 5, 5, 7, 7, 5, 0, 0, 0},
	{0, 0, 0, 0, 5, 7, 7, 7, 7, 7, 7, 5, 0, 0, 0, 0},
	{0, 0, 0, 5, 7, 7, 5, 7, 7, 5, 7, 7, 5, 0, 0, 0},
	{0, 0, 0, 5, 7, 7, 7, 7, 7, 7, 7, 7, 5, 0, 0, 0},
	{0, 0, 0, 0, 5, 7, 6, 6, 6, 6, 7, 5, 0, 0, 0, 0},
	{0, 0, 5, 5, 5, 7, 7, 7, 7, 7, 7, 5, 5, 5, 0, 0},
	{0, 5, 7, 7, 5, 7, 7, 7, 7, 7, 7, 5, 7, 7, 5, 0},
	{0, 5, 7, 6, 5, 5, 7, 7, 7, 7, 5, 5, 6, 7, 5, 0},
	{0, 0, 5, 5, 0, 5, 7, 7, 7, 7, 5, 0, 5, 5, 0, 0},
	{0, 0, 0, 0, 0, 5, 7, 6, 6, 7, 5, 0, 0, 0, 0, 0},
	{0, 0, 0, 0, 5, 7, 6, 5, 5, 6, 7, 5, 0, 0, 0, 0},
	{0, 0, 0, 0, 5, 7, 5, 0, 0, 5, 7, 5, 0, 0, 0, 0},
	{0, 0, 0, 5, 7, 7, 5, 0, 0, 5, 7, 7, 5, 0, 0, 0},
	{0, 0, 0, 5, 5, 5, 5, 0, 0, 5, 5, 5, 5, 0, 0, 0},
};

static void enemy_place(u16 camera_x, u16 camera_y) {

	/* The ASIC does not clip sprites against our frame and HUD.
	 * For this first trial, hide a partially visible sprite instead
	 * of drawing over the guards. Partial clipping comes later. */
	if (g_enemy_x < camera_x + VIDEO_PLAYFIELD_X ||
		g_enemy_x + ENEMY_SIZE > camera_x + VIDEO_PLAYFIELD_X + VIDEO_PLAYFIELD_WIDTH ||
		ENEMY_Y < camera_y ||
		ENEMY_Y + ENEMY_SIZE > camera_y + VIDEO_PLAYFIELD_HEIGHT) {

		if (g_visible) {
			ENEMY_ATTR[ASIC_SPRITE_MAG_OFFSET] = 0;
			g_visible = 0;
		}
		return;
	}

	/* ASIC X is in Mode 2 units. Magnification 2x1 makes the
	 * displayed pattern 16 Mode 1 pixels by 16 scanlines. */
	u16 x = (g_enemy_x - camera_x) * 2u;
	u16 y = VIDEO_PLAYFIELD_Y + ENEMY_Y - camera_y;

	if (x != g_screen_x) {
		ENEMY_ATTR[0] = (u8)x;
		ENEMY_ATTR[1] = (u8)(x >> 8);
		g_screen_x = x;
	}
	if (y != g_screen_y) {
		ENEMY_ATTR[2] = (u8)y;
		ENEMY_ATTR[3] = (u8)(y >> 8);
		g_screen_y = y;
	}

	if (!g_visible) {
		ENEMY_ATTR[ASIC_SPRITE_MAG_OFFSET] = ENEMY_MAG;
		g_visible = 1;
	}
}

void enemy_init(void) {

	ENEMY_ATTR[ASIC_SPRITE_MAG_OFFSET] = 0;
	cpct_memcpy((void *)ENEMY_PATTERN, g_enemy_pattern, sizeof(g_enemy_pattern));

	/* Palette register zero corresponds to sprite ink 1. */
	ASIC_SPRITE_PALETTE[4] = cpctm_asicColor(0, 0, 0);
	ASIC_SPRITE_PALETTE[5] = cpctm_asicColor(6, 4, 3);
	ASIC_SPRITE_PALETTE[6] = cpctm_asicColor(15, 12, 7);

	g_enemy_x = ENEMY_X_MIN;
	g_enemy_left = 0;
	g_screen_x = 0xFFFFu;
	g_screen_y = 0xFFFFu;
	g_visible = 0;

	enemy_place(0, 0);
}

void enemy_tick(u16 camera_x, u16 camera_y) {

	/* Present the previous prepared world step against the camera
	 * just committed by the raster scheduler, like the player.
	 * No framebuffer drawing, masking or pattern upload here. */
	enemy_place(camera_x, camera_y);

	if (g_enemy_x == ENEMY_X_MAX)
		g_enemy_left = 1;
	else if (g_enemy_x == ENEMY_X_MIN)
		g_enemy_left = 0;

	if (g_enemy_left)
		g_enemy_x -= ENEMY_STEP;
	else
		g_enemy_x += ENEMY_STEP;
}
