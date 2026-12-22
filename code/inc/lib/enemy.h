#pragma once

#include <cpctelera.h>

#define ENEMY_COUNT 8u

/* Prepare the enemy artwork, palette and starting positions. */
void enemy_init(void);

/* Prepare the next pursuit steps towards assigned offsets around the player.
 * Alternates four actors per tick and prepares occlusion but does not touch the ASIC. */
void enemy_step(u16 target_x, u16 target_y);
