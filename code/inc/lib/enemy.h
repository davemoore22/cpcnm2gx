#pragma once

#include <cpctelera.h>

/* Initialise the first enemy AFTER the ASIC has been paged in.
 * The pattern and palette are uploaded only once. */
void enemy_init(void);

/* Present the current world position against the committed camera,
 * then prepare the next two-pixel patrol step. */
void enemy_tick(u16 camera_x, u16 camera_y);
