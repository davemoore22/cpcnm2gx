#pragma once

#include <cpctelera.h>
#include "lib/video.h"

/* Preferred screen-centred feet offset, also the initial world spawn. */
#define PLAYER_FEET_X (VIDEO_PLAYFIELD_X + VIDEO_PLAYFIELD_WIDTH / 2u)
#define PLAYER_FEET_Y (VIDEO_PLAYFIELD_HEIGHT / 2u + 7u)

/* One hardware sprite, with independent world coordinates. */
void player_init(void);

/* Render animation and wall occlusion at the current world feet position. */
void player_update(u8 movement, u16 world_x, u16 world_y);

/* Present the current position, resolve movement and return the camera
 * step for the next game boundary. */
u8 player_step(u8 request, u16 camera_x, u16 camera_y);

/* World feet position, including the step prepared for the next tick. */
void player_get_position(u16 *x, u16 *y);
