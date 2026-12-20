#pragma once

/* System Includes */
#include <cpctelera.h>

/* Display Geometry (Mode 1; pixels unless otherwise specified). */
#define VIDEO_MODE 1u
#define VIDEO_SCREEN_WIDTH 320u
#define VIDEO_SCREEN_HEIGHT 200u
#define VIDEO_SCREEN_BYTES (VIDEO_SCREEN_WIDTH / 4u)
#define VIDEO_CHAR_HEIGHT 8u

/* Display regions (not yet a hardware screen split). */
#define VIDEO_FRAME_TOP_HEIGHT 8u
#define VIDEO_FRAME_SIDE_WIDTH 8u
#define VIDEO_FRAME_BOTTOM_HEIGHT 8u

#define VIDEO_PLAYFIELD_X VIDEO_FRAME_SIDE_WIDTH
#define VIDEO_PLAYFIELD_Y VIDEO_FRAME_TOP_HEIGHT
#define VIDEO_PLAYFIELD_WIDTH (VIDEO_SCREEN_WIDTH - 2u * VIDEO_FRAME_SIDE_WIDTH)
#define VIDEO_PLAYFIELD_HEIGHT 160u

#define VIDEO_PLAYFIELD_X_BYTES (VIDEO_PLAYFIELD_X / 4u)
#define VIDEO_PLAYFIELD_WIDTH_BYTES (VIDEO_PLAYFIELD_WIDTH / 4u)

#define VIDEO_FRAME_BOTTOM_Y (VIDEO_PLAYFIELD_Y + VIDEO_PLAYFIELD_HEIGHT)
#define VIDEO_HUD_Y (VIDEO_FRAME_BOTTOM_Y + VIDEO_FRAME_BOTTOM_HEIGHT)
#define VIDEO_HUD_HEIGHT (VIDEO_SCREEN_HEIGHT - VIDEO_HUD_Y)

#if VIDEO_FRAME_SIDE_WIDTH % 4u
#error Frame sides must be byte aligned in Mode 1.
#endif

#if VIDEO_HUD_Y >= VIDEO_SCREEN_HEIGHT
#error Display regions exceed the screen height.
#endif

/* Current video memory layout (one standard CPC screen). */
#define VIDEO_VRAM_BASE 0xC000u
#define VIDEO_VRAM_SIZE 0x4000u
#define VIDEO_CRTC_START 0x3000u

/* Initialise the display and its raster schedule after hardware_init().
 * Returns 0 if the raster schedule is invalid (red border). */
u8 video_init(void);
