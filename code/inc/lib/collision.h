#pragma once

#include <cpctelera.h>

/* Build footprint masks after loading the cave. */
void collision_init(void);

/* A logical map tile, independent of background pixels and the camera. */
u8 collision_tile_walkable(u8 u, u8 v);

/* Test the actor's feet (projected world pixels), not the sprite bounds.
 * The footprint is a small square in logical isometric space. */
u8 collision_walkable(u16 x, u16 y);

/* Resolve a normalised screen movement mask.
 * A blocked diagonal slides along an available axis instead. */
u8 collision_resolve(u8 movement, u16 x, u16 y);
