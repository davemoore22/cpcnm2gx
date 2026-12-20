#pragma once

/* Draw the initial static Mode 1 frame, playfield test grid and HUD.
 * Requires a standard 80-byte-wide display at VIDEO_VRAM_BASE.
 * Call before enabling raster interrupts; no work is repeated per frame. */
void layout_draw(void);
