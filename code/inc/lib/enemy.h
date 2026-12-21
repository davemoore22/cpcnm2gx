#pragma once

#include <cpctelera.h>

#define ENEMY_COUNT 8u
#define ENEMY_SLOT_FIRST 1u

/* Initialise eight diagnostic hardware enemies AFTER the ASIC is mapped.
 * Each slot gets its initial head and body; the palette inks are shared. */
void enemy_init(void);

/* Present the current world positions against the committed camera,
 * then prepare the next two-pixel patrol steps. */
void enemy_tick(u16 camera_x, u16 camera_y);
