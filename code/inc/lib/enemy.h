#pragma once

#include <cpctelera.h>

#define ENEMY_COUNT 8u
#define ENEMY_SLOT_FIRST 1u

/* Initialise eight hardware enemies AFTER the ASIC is mapped.
 * Each slot gets its initial head and body; the palette inks are shared. */
void enemy_init(void);

/* Present prepared world positions against the committed camera. */
void enemy_present(u16 camera_x, u16 camera_y);

/* Prepare the next pursuit steps towards assigned offsets around the player.
 * Alternates four actors per tick; prepares occlusion but does not touch the ASIC. */
void enemy_step(u16 target_x, u16 target_y);
