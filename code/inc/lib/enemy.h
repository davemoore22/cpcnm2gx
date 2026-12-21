#pragma once

#include <cpctelera.h>

/* Stage 6a: one stationary, masked Mode 1 enemy. These hooks composite
 * only the world bytes just restored by the scrolling floor renderer.
 * Both use world coordinates, not screen or CRTC-relative positions. */
void enemy_overlay_span(u16 world_y, u8 world_word, u8 skip_first);
void enemy_overlay_column(u16 world_y, u8 world_word);
