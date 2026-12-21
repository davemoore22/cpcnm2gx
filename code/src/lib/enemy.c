#include "lib/enemy.h"
#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/collision.h"
#include "lib/scroll.h"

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
	u8 left;
} enemy_spawn_t;

typedef struct {
	u16 world_x, world_y, screen_x;
	u8 screen_y, left, visible, displayed_left;
} enemy_state_t;

/* The original eight diagnostic positions, now expressed as world feet.
 * All eight positions are walkable in the current cave. */
static const enemy_spawn_t g_spawns[ENEMY_COUNT] = {
	{192, 103, 0}, {288, 103, 1},
	{206,  79, 0}, {248,  79, 1},
	{168, 127, 1}, {272, 127, 0},
	{208, 151, 1}, {290, 151, 0},
};

/* Eight assigned attack positions on a projected 48x24 ellipse.
 * The table is indexed by enemy slot, not by the player's facing.
 * Signed deltas let goals extend past the world edge without wrapping;
 * collision_resolve still rejects any illegal movement. */
static const signed char g_attack_offsets[ENEMY_COUNT][2] = {
	{-24,   0}, {24,   0},
	{-18,  -8}, {18,  -8},
	{-18,   8}, {18,   8},
	{  0, -12}, { 0,  12},
};

static enemy_state_t g_enemies[ENEMY_COUNT];
static u8 g_move_phase;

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

		++e;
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
			g_enemy_heads[g_spawns[i].left], sizeof(g_enemy_heads[0]));
		cpct_memcpy((void *)(ASIC_SPRITE_PATTERN + ((u16)slot << 8) + 128u),
			g_enemy_body, sizeof(g_enemy_body));

		g_enemies[i].world_x = g_spawns[i].x;
		g_enemies[i].world_y = g_spawns[i].y;
		g_enemies[i].left = g_spawns[i].left;
		g_enemies[i].displayed_left = g_spawns[i].left;
		g_enemies[i].screen_x = 0xFFFFu;
		g_enemies[i].screen_y = 0xFFu;
		g_enemies[i].visible = 0;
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
		int dx = (int)target_x - (int)e->world_x + g_attack_offsets[i][0];
		int dy = (int)target_y - (int)e->world_y + g_attack_offsets[i][1];

		if (dx < -ENEMY_STOP_RADIUS)
			request = SCROLL_LEFT;
		else if (dx > ENEMY_STOP_RADIUS)
			request = SCROLL_RIGHT;
		if (dy < -ENEMY_STOP_RADIUS)
			request |= SCROLL_UP;
		else if (dy > ENEMY_STOP_RADIUS)
			request |= SCROLL_DOWN;

		if (!request)
			continue;

		u8 movement = collision_resolve(request, e->world_x, e->world_y);

		if (movement & SCROLL_LEFT) {
			e->world_x -= SCROLL_STEP;
			e->left = 1;
		} else if (movement & SCROLL_RIGHT) {
			e->world_x += SCROLL_STEP;
			e->left = 0;
		}

		if (movement & SCROLL_UP)
			e->world_y -= SCROLL_STEP;
		else if (movement & SCROLL_DOWN)
			e->world_y += SCROLL_STEP;
		/* Vertical-only movement retains the previous horizontal face. */
	}

	g_move_phase ^= 1u;
}
