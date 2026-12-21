#pragma once

#include <cpctelera.h>

/* Fixed projected cave fixture, generated from a logical map offline. */
#define FLOOR_WORLD_HEIGHT 512u
#define FLOOR_WORLD_WIDTH 512u

/* Draw the initially visible 160 scanlines into the playfield ring. */
void floor_init(void);

/* Composite a clipped dirty strip directly from the cave dictionary.
 * Width is 1..5 bytes, masks are (keep,data) pairs, row stride 10 bytes.
 * The caller supplies the resident intersection and the matching mask
 * pointer. Every destination byte is written exactly once. */
void floor_composite_strip(u16 y, u8 first, u8 width, u8 rows, const u8 *mask);

/* Draw 39 words of a world line at the given absolute horizontal word
 * coordinate. At fine X=0 the first word is hidden; skip it if it would
 * overlap the old viewport while moving diagonally.
 */
void floor_draw_span(u16 world_y, u8 world_word, u8 skip_first);

/* Draw one absolute world word (two Mode 1 bytes) on all 160 scanlines
 * of the current viewport. Only call for the hidden incoming edge.
 */
void floor_draw_column(u16 world_y, u8 world_word);

/* Lower eight sprite rows across its full 16-pixel width.
 * world_x is the left edge (even); lower_y+7 is the feet's depth.
 * Each row mask uses bit 0 for the leftmost two pixels, bit 7 for
 * the rightmost pair. A set bit requests transparent sprite pixels.
 */
void floor_lower_occlusion(u16 world_x, u16 lower_y, u8 *rows);
