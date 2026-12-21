#pragma once

#include <cpctelera.h>

/* Initialise the patrol before drawing the first viewport. */
void enemy_init(void);

/* Advance the diagnostic patrol, restoring and redrawing only resident
 * world bytes. Run before preparing the next camera step. */
void enemy_tick(u16 camera_x, u16 camera_y);

/* Composite only the world bytes just restored by the floor renderer. */
void enemy_overlay_span(u16 world_y, u8 world_word, u8 skip_first);
void enemy_overlay_column(u16 world_y, u8 world_word);
