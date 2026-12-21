#include "lib/player.h"
#include "lib/hardware.h"
#include "lib/video.h"

/* Temporary 16x16 player pattern. Pen 0 is transparent. */
static const u8 g_player_pattern[256] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
	0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0,
	0, 0, 0, 1, 2, 2, 3, 3, 3, 3, 2, 2, 1, 0, 0, 0,
	0, 0, 0, 1, 2, 1, 3, 4, 4, 3, 1, 2, 1, 0, 0, 0,
	0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0,
	0, 0, 0, 1, 1, 2, 2, 2, 2, 2, 2, 1, 1, 0, 0, 0,
	0, 0, 1, 2, 2, 2, 2, 4, 4, 2, 2, 2, 2, 1, 0, 0,
	0, 0, 1, 1, 2, 1, 2, 4, 4, 2, 1, 2, 1, 1, 0, 0,
	0, 0, 0, 0, 1, 2, 2, 2, 2, 2, 2, 1, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 1, 2, 2, 2, 2, 1, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 1, 2, 2, 1, 1, 2, 2, 1, 0, 0, 0, 0,
	0, 0, 0, 1, 1, 2, 1, 0, 0, 1, 2, 1, 1, 0, 0, 0,
	0, 0, 0, 1, 1, 1, 1, 0, 0, 1, 1, 1, 1, 0, 0, 0,
};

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
	for (u16 i = 0; i < sizeof(g_player_pattern); ++i)
		ASIC_SPRITE_PATTERN[i] = g_player_pattern[i];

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
