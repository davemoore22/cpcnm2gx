#pragma once

#include <cpctelera.h>
#include "lib/video.h"

/* Feet in projected world pixels relative to the camera origin. */
#define PLAYER_FEET_X (VIDEO_PLAYFIELD_X + VIDEO_PLAYFIELD_WIDTH / 2u)
#define PLAYER_FEET_Y (VIDEO_PLAYFIELD_HEIGHT / 2u + 7u)

/* One screen-centred hardware sprite. */
void player_init(void);

/* Accepted screen-space movement mask from scroll_poll_input(). */
void player_update(u8 movement, u16 camera_x, u16 camera_y);
