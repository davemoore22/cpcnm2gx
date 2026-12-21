#pragma once

#include <cpctelera.h>

/* One screen-centred hardware sprite. */
void player_init(void);

/* Accepted screen-space movement mask from scroll_poll_input(). */
void player_update(u8 movement, u16 camera_x, u16 camera_y);
