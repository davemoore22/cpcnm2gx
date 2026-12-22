#pragma once

#include <cpctelera.h>
#include "lib/enemy.h"

/* Logical identities stay fixed. Only the display order changes. */
#define ACTOR_COUNT (1u + ENEMY_COUNT)
typedef struct {
	u16 world_x, world_y;
	const u8 *head, *body;
	u8 mask[8];
} actor_t;

extern actor_t g_actors[ACTOR_COUNT]; /* Player first, then enemies. */

void actors_init(void);
void actors_sort(void);
void actors_present(u16 camera_x, u16 camera_y);
