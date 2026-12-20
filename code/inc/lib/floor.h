#pragma once

#include <cpctelera.h>

/* Projected screen-space floor, not yet a logical room/tile map. */
#define FLOOR_WORLD_HEIGHT 512u
#define FLOOR_WORLD_WIDTH 512u

/* Draw the initially visible 160 scanlines into the playfield ring. */
void floor_init(void);

/* Draw one world scanline at its corresponding circular VRAM address.
 * Caller must guarantee it is outside the currently displayed window.
 */
void floor_draw_line(u16 world_y);


/* Draw 39 words of a world line at the given absolute horizontal word
 * coordinate. At fine X=0 the first word is hidden; skip it if it would
 * overlap the old viewport while moving diagonally.
 */
void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first);

/* Draw one absolute world word (two Mode 1 bytes) on all 160 scanlines
 * of the current viewport. Only call for the hidden incoming edge.
 */
void floor_draw_column(u16 world_y, u8 world_word);
