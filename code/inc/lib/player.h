#pragma once

#include <cpctelera.h>
#include "lib/video.h"

/* Preferred screen-centred feet offset, also the initial world spawn. */
#define PLAYER_FEET_X (VIDEO_PLAYFIELD_X + VIDEO_PLAYFIELD_WIDTH / 2u)
#define PLAYER_FEET_Y (VIDEO_PLAYFIELD_HEIGHT / 2u + 7u)

/* One hardware sprite, with independent world coordinates. */
void player_init(void);

/* Prepare the player and return camera movement for the next tick. */
u8 player_step(u8 request);

/* World feet position, including the step prepared for the next tick. */
void player_get_position(u16 *x, u16 *y);
