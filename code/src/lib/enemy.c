#include "lib/enemy.h"
#include "lib/hardware.h"
#include "lib/video.h"

/* Hardware stress test. Slots 1..8 are enemies, slot 0 is the
 * player. Slots 9..15 remain available for projectiles/effects. */
#define ENEMY_SIZE 16u
#define ENEMY_STEP 2u
#define ENEMY_MAG 0x09u

#if ENEMY_SLOT_FIRST + ENEMY_COUNT > ASIC_SPRITE_COUNT
#error Enemy slots exceed the hardware sprite budget
#endif

typedef struct {
	u16 min_x, max_x, start_x;
	u8 y, start_left;
} enemy_patrol_t;

typedef struct {
	u16 world_x, screen_x;
	u8 screen_y, left, visible, displayed_left;
} enemy_state_t;

/* Eight independent horizontal patrols in clear floor, arranged
 * in four lanes. Each lane's two patrols stay at least one sprite
 * width apart. All eight are visible in the initial viewport. */
static const enemy_patrol_t g_patrols[ENEMY_COUNT] = {
	{184, 248, 184,  88, 0},
	{264, 290, 280,  88, 1},
	{190, 204, 198,  64, 0},
	{224, 242, 240,  64, 1},
	{144, 190, 160, 112, 1},
	{220, 280, 264, 112, 0},
	{192, 222, 200, 136, 1},
	{256, 290, 282, 136, 0},
};

static enemy_state_t g_enemies[ENEMY_COUNT];

/* The shared sprite palette uses indices 1-4 for the player.
 * Enemy indices 5-7 are opaque outline, shade and gold highlight.
 * Zero is transparent, including the corners of the pattern. */
static const u8 g_enemy_heads[2][8][ENEMY_SIZE] = {
	{ /* East (right) */
		{0, 0, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 5, 7, 5, 0, 0, 5, 0, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 5, 7, 7, 5, 5, 7, 5, 0, 0, 0, 0, 0, 0},
		{0, 0, 0, 0, 5, 7, 7, 7, 7, 7, 5, 0, 0, 0, 0, 0},
		{0, 0, 0, 5, 7, 7, 7, 5, 7, 7, 7, 5, 5, 0, 0, 0},
		{0, 0, 0, 5, 7, 7, 7, 7, 7, 7, 7, 7, 7, 5, 0, 0},
		{0, 0, 0, 0, 5, 7, 6, 6, 6, 6, 7, 7, 5, 0, 0, 0},
		{0, 0, 5, 5, 5, 7, 7, 7, 7, 7, 7, 5, 5, 5, 0, 0},
	},
	{ /* West (left) */
		{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 0, 5, 0, 0, 5, 7, 5, 0, 0, 0},
		{0, 0, 0, 0, 0, 0, 5, 7, 5, 5, 7, 7, 5, 0, 0, 0},
		{0, 0, 0, 0, 0, 5, 7, 7, 7, 7, 7, 5, 0, 0, 0, 0},
		{0, 0, 0, 5, 5, 7, 7, 7, 5, 7, 7, 7, 5, 0, 0, 0},
		{0, 0, 5, 7, 7, 7, 7, 7, 7, 7, 7, 7, 5, 0, 0, 0},
		{0, 0, 0, 5, 7, 7, 6, 6, 6, 6, 7, 5, 0, 0, 0, 0},
		{0, 0, 5, 5, 5, 7, 7, 7, 7, 7, 7, 5, 5, 5, 0, 0},
	},
};

static const u8 g_enemy_body[8][ENEMY_SIZE] = {
	{0, 5, 7, 7, 5, 7, 7, 7, 7, 7, 7, 5, 7, 7, 5, 0},
	{0, 5, 7, 6, 5, 5, 7, 7, 7, 7, 5, 5, 6, 7, 5, 0},
	{0, 0, 5, 5, 0, 5, 7, 7, 7, 7, 5, 0, 5, 5, 0, 0},
	{0, 0, 0, 0, 0, 5, 7, 6, 6, 7, 5, 0, 0, 0, 0, 0},
	{0, 0, 0, 0, 5, 7, 6, 5, 5, 6, 7, 5, 0, 0, 0, 0},
	{0, 0, 0, 0, 5, 7, 5, 0, 0, 5, 7, 5, 0, 0, 0, 0},
	{0, 0, 0, 5, 7, 7, 5, 0, 0, 5, 7, 7, 5, 0, 0, 0},
	{0, 0, 0, 5, 5, 5, 5, 0, 0, 5, 5, 5, 5, 0, 0, 0},
};

/* Present all slots against the same committed camera. Compute the
 * permitted top-left bounds once, not separately for each enemy. */
static void enemy_update_all(u16 camera_x, u16 camera_y, u8 advance) {

	u16 left = camera_x + VIDEO_PLAYFIELD_X;
	u16 right = left + VIDEO_PLAYFIELD_WIDTH - ENEMY_SIZE;
	u16 bottom = camera_y + VIDEO_PLAYFIELD_HEIGHT - ENEMY_SIZE;

	enemy_state_t *e = g_enemies;
	const enemy_patrol_t *p = g_patrols;
	volatile u8 *attr = ASIC_SPRITE_ATTR + ENEMY_SLOT_FIRST * ASIC_SPRITE_ATTR_STRIDE;

	for (u8 i = 0; i < ENEMY_COUNT; ++i) {

		/* At the endpoint, face the direction of the next step. */
		if (advance) {
			if (e->world_x == p->max_x)
				e->left = 1;
			else if (e->world_x == p->min_x)
				e->left = 0;
		}

		/* For now, disable partially visible sprites rather than
		 * allow hardware graphics to overlap the guards or HUD. */
		if (e->world_x >= left && e->world_x <= right &&
			p->y >= camera_y && p->y <= bottom) {

			u16 x = (e->world_x - camera_x) * 2u;
			u8 y = (u8)(VIDEO_PLAYFIELD_Y + p->y - camera_y);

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
			if (e->left != e->displayed_left) {
				cpct_memcpy((void *)(ASIC_SPRITE_PATTERN +
					((u16)(ENEMY_SLOT_FIRST + i) << 8)),
					g_enemy_heads[e->left], sizeof(g_enemy_heads[0]));
				e->displayed_left = e->left;
			}

			if (!e->visible) {
				attr[ASIC_SPRITE_MAG_OFFSET] = ENEMY_MAG;
				e->visible = 1;
			}
		} else if (e->visible) {
			attr[ASIC_SPRITE_MAG_OFFSET] = 0;
			e->visible = 0;
		}

		/* Advance all patrols, even if they are off-screen.
		 * No AI or collision checks. */
		if (advance) {
			if (e->left)
				e->world_x -= ENEMY_STEP;
			else
				e->world_x += ENEMY_STEP;
		}

		++e;
		++p;
		attr += ASIC_SPRITE_ATTR_STRIDE;
	}
}

void enemy_init(void) {

	/* Palette register zero corresponds to sprite ink 1. */
	ASIC_SPRITE_PALETTE[4] = cpctm_asicColor(0, 0, 0);
	ASIC_SPRITE_PALETTE[5] = cpctm_asicColor(6, 4, 3);
	ASIC_SPRITE_PALETTE[6] = cpctm_asicColor(15, 12, 7);

	/* Each slot gets its initial facing and the shared lower body.
	 * Subsequent turns only change the first 128 bytes. */
	for (u8 i = 0; i < ENEMY_COUNT; ++i) {
		u8 slot = ENEMY_SLOT_FIRST + i;
		volatile u8 *attr = ASIC_SPRITE_ATTR + slot * ASIC_SPRITE_ATTR_STRIDE;

		attr[ASIC_SPRITE_MAG_OFFSET] = 0;
		attr[3] = 0; /* all displayed Y coordinates fit in a byte */
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + ((u16)slot << 8)),
			g_enemy_heads[g_patrols[i].start_left], sizeof(g_enemy_heads[0]));
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + ((u16)slot << 8) + 128u),
			g_enemy_body, sizeof(g_enemy_body));

		g_enemies[i].world_x = g_patrols[i].start_x;
		g_enemies[i].left = g_patrols[i].start_left;
		g_enemies[i].displayed_left = g_patrols[i].start_left;
		g_enemies[i].screen_x = 0xFFFFu;
		g_enemies[i].screen_y = 0xFFu;
		g_enemies[i].visible = 0;
	}

	enemy_update_all(0, 0, 0);
}

void enemy_tick(u16 camera_x, u16 camera_y) {

	/* Present the previous prepared world steps against the camera
	 * just committed by the raster scheduler, then prepare the next. */
	enemy_update_all(camera_x, camera_y, 1);
}
