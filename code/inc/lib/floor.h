#pragma once

#include <cpctelera.h>

/* Fixed projected cave fixture, generated from a logical map offline. */
#define FLOOR_WORLD_HEIGHT 512u
#define FLOOR_WORLD_WIDTH 512u

/* Draw the initially visible 160 scanlines into the playfield ring. */
void floor_init(void);

/* Draw 39 words of a world line at the given absolute horizontal word
 * coordinate. At fine X=0 the first word is hidden; skip it if it would
 * overlap the old viewport while moving diagonally.
 */
void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first);

/* Draw one absolute world word (two Mode 1 bytes) on all 160 scanlines
 * of the current viewport. Only call for the hidden incoming edge.
 */
void floor_draw_column(u16 world_y, u8 world_word);

/* Test lower eight sprite rows at a single screen-space world X.
 * Bit 0 corresponds to lower_y, bit 7 to the feet at lower_y+7.
 * A set bit means visible foreground rock is nearer than the feet.
 */
u8 floor_lower_occlusion(u16 world_x, u16 lower_y);
