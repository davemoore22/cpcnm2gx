#include "lib/enemy.h"
#include "lib/video.h"

/* The first fixture stands near the player in the starting room.
 * X is word-aligned for this stage; Y may be any scanline.
 * Feet: (192, 103). All 16 rows are in front of clear floor. */
#define ENEMY_X 184u
#define ENEMY_Y 88u
#define ENEMY_WIDTH 16u
#define ENEMY_HEIGHT 16u
#define ENEMY_FIRST_BYTE (ENEMY_X / 4u)
#define ENEMY_END_BYTE ((ENEMY_X + ENEMY_WIDTH) / 4u)
#define ENEMY_RING_MASK 0x07FFu

/* Four (keep mask, Mode 1 pixel data) pairs per scanline.
 * Transparent pixels preserve BOTH interleaved colour bits.
 * Black (pen 3) is an ordinary opaque colour for the outline.
 * Original diagnostic creature; 128 bytes of resident const data.
 */
static const u8 g_enemy_sprite[ENEMY_HEIGHT][8] = {
	{0xFFu, 0x00u, 0x77u, 0x88u, 0xEEu, 0x11u, 0xFFu, 0x00u},
	{0xEEu, 0x11u, 0x33u, 0x4Cu, 0xCCu, 0x23u, 0x77u, 0x88u},
	{0xEEu, 0x11u, 0x00u, 0x3Fu, 0x00u, 0xCFu, 0x77u, 0x88u},
	{0xFFu, 0x00u, 0x00u, 0x8Fu, 0x00u, 0x1Fu, 0xFFu, 0x00u},
	{0xEEu, 0x11u, 0x00u, 0x2Fu, 0x00u, 0x4Fu, 0x77u, 0x88u},
	{0xEEu, 0x11u, 0x00u, 0x0Fu, 0x00u, 0x0Fu, 0x77u, 0x88u},
	{0xFFu, 0x00u, 0x00u, 0xBCu, 0x00u, 0xD3u, 0xFFu, 0x00u},
	{0xCCu, 0x33u, 0x00u, 0x8Fu, 0x00u, 0x1Fu, 0x33u, 0xCCu},
	{0x88u, 0x47u, 0x00u, 0x8Fu, 0x00u, 0x1Fu, 0x11u, 0x2Eu},
	{0x88u, 0x56u, 0x00u, 0xCFu, 0x00u, 0x3Fu, 0x11u, 0xA6u},
	{0xCCu, 0x33u, 0x88u, 0x47u, 0x11u, 0x2Eu, 0x33u, 0xCCu},
	{0xFFu, 0x00u, 0x88u, 0x56u, 0x11u, 0xA6u, 0xFFu, 0x00u},
	{0xFFu, 0x00u, 0x00u, 0xBDu, 0x00u, 0xDBu, 0xFFu, 0x00u},
	{0xFFu, 0x00u, 0x11u, 0xAEu, 0x88u, 0x57u, 0xFFu, 0x00u},
	{0xEEu, 0x11u, 0x11u, 0x2Eu, 0x88u, 0x47u, 0x77u, 0x88u},
	{0xEEu, 0x11u, 0x11u, 0xEEu, 0x88u, 0x77u, 0x77u, 0x88u},
};

/* Composite a clipped interval of one row. 'end' is exclusive.
 * The exact CPC raster-ring address matches floor_draw_span.
 * The mask/pixel pairs are precomputed, so there is no pixel loop. */
static void enemy_blit_row(u16 y, u8 first, u8 end) {

	u8 *plane = (u8 *)VIDEO_VRAM_BASE + ((y & 7u) << 11);
	u16 offset = ((y >> 3) * VIDEO_SCROLL_BYTES + first) & ENEMY_RING_MASK;
	const u8 *src = g_enemy_sprite[y - ENEMY_Y] + ((first - ENEMY_FIRST_BYTE) << 1);

	do {
		plane[offset] = (plane[offset] & src[0]) | src[1];
		src += 2;
		offset = (offset + 1u) & ENEMY_RING_MASK;
	} while (++first < end);
}

void enemy_overlay_span(u16 world_y, u8 world_word, u8 skip_first) {

	/* Clip to the exact regenerated interval, including the skipped
	 * hidden first word on aligned diagonal scrolls. */
	if (world_y < ENEMY_Y || world_y >= ENEMY_Y + ENEMY_HEIGHT)
		return;

	u8 first = (world_word << 1) + (skip_first ? 2u : 0u);
	u8 end = (world_word << 1) + VIDEO_SCROLL_BYTES;

	if (end <= ENEMY_FIRST_BYTE || first >= ENEMY_END_BYTE)
		return;
	if (first < ENEMY_FIRST_BYTE)
		first = ENEMY_FIRST_BYTE;
	if (end > ENEMY_END_BYTE)
		end = ENEMY_END_BYTE;

	enemy_blit_row(world_y, first, end);
}

void enemy_overlay_column(u16 world_y, u8 world_word) {

	/* A streamed CRTC word is two Mode 1 bytes. Only touch the
	 * intersection with the enemy, never its currently visible bytes. */
	u8 first = world_word << 1;
	u8 end = first + 2u;

	if (end <= ENEMY_FIRST_BYTE || first >= ENEMY_END_BYTE)
		return;

	u16 bottom = world_y + VIDEO_PLAYFIELD_HEIGHT;

	if (bottom <= ENEMY_Y || world_y >= ENEMY_Y + ENEMY_HEIGHT)
		return;
	if (world_y < ENEMY_Y)
		world_y = ENEMY_Y;
	if (bottom > ENEMY_Y + ENEMY_HEIGHT)
		bottom = ENEMY_Y + ENEMY_HEIGHT;
	if (first < ENEMY_FIRST_BYTE)
		first = ENEMY_FIRST_BYTE;
	if (end > ENEMY_END_BYTE)
		end = ENEMY_END_BYTE;

	do {
		enemy_blit_row(world_y, first, end);
	} while (++world_y < bottom);
}
