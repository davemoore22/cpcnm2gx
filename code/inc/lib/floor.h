#pragma once

#include <cpctelera.h>

/* Projected screen-space floor, not yet a logical room/tile map. */
#define FLOOR_WORLD_HEIGHT 512u

/* Draw the initially visible 160 scanlines into the playfield ring. */
void floor_init(void);

/* Draw one world scanline at its corresponding circular VRAM address.
 * Caller must guarantee it is outside the currently displayed window.
 */
void floor_draw_line(u16 world_y);
