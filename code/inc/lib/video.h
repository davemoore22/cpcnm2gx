#pragma once

/* System Includes */
#include <cpctelera.h>

/* Display Geometry (Mode 1; pixels unless otherwise specified). */
#define VIDEO_MODE 1u
#define VIDEO_SCREEN_WIDTH 320u
#define VIDEO_SCREEN_HEIGHT 200u
#define VIDEO_SCREEN_BYTES (VIDEO_SCREEN_WIDTH / 4u)
#define VIDEO_CHAR_HEIGHT 8u

/* Display regions. */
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

/* Main video memory layout. */
#define VIDEO_VRAM_BASE 0xC000u
#define VIDEO_VRAM_SIZE 0x4000u
#define VIDEO_CRTC_START 0x3000u

/* Linear HUD: 24 consecutive 80-byte scanlines. */
#define VIDEO_HUD_BASE 0x8000u
#define VIDEO_HUD_SSA 0x2000u
#define VIDEO_HUD_SIZE (VIDEO_SCREEN_BYTES * VIDEO_HUD_HEIGHT)
#define VIDEO_HUD_CRTC_CHARS (VIDEO_SCREEN_BYTES / 2u)

/* 39 CRTC words per scrolling row, with the first word masked by SSCR.
 * HUD timing uses the full 40-word width.
 */
#define VIDEO_SCROLL_CRTC_CHARS (VIDEO_HUD_CRTC_CHARS - 1u)
#define VIDEO_SCROLL_BYTES (VIDEO_SCROLL_CRTC_CHARS * 2u)

/* Tested R9 switch and DMA2 one-shot timing (HSYNC ticks). */
#define VIDEO_HUD_SWITCH_PRI 173u
/* R9=0: C4 advances each scanline. PRI encodes C4=31, C9=0,
 * expected around physical line 185, in the inter-row text gap.
 */
#define VIDEO_HUD_VALUE_PRI 248u
#define VIDEO_HUD_DMA_PAUSE 50u
#define VIDEO_HUD_DMA_PROGRAM (VIDEO_HUD_BASE + VIDEO_HUD_SIZE)

#if VIDEO_HUD_SWITCH_PRI <= VIDEO_FRAME_BOTTOM_Y || VIDEO_HUD_SWITCH_PRI >= VIDEO_SCREEN_HEIGHT
#error Invalid HUD R9 switch PRI.
#endif

#if VIDEO_HUD_VALUE_PRI <= VIDEO_HUD_SWITCH_PRI || VIDEO_HUD_VALUE_PRI > 248u || (VIDEO_HUD_VALUE_PRI & 7u)
#error Invalid linear HUD value PRI.
#endif

#if (VIDEO_HUD_DMA_PROGRAM & 1u) || VIDEO_HUD_SIZE + 4u > 0x800u
#error HUD and aligned DMA words must fit in one 2 KB raster slice.
#endif

/* The fixed top and bottom guards share one padded row in physical RAM
 * underneath the ASIC mapping. Fine scroll and width may change here.
 * Start from a freshly reset machine and initialise before paging ASIC.
 */
#define VIDEO_SEPARATOR_RAM 0x4000u
#define VIDEO_SEPARATOR_ROW_BYTES VIDEO_SCREEN_BYTES
#define VIDEO_SEPARATOR_PLANE_BYTES (3u * VIDEO_SEPARATOR_ROW_BYTES)
#define VIDEO_SEPARATOR_SSA (0x1000u + VIDEO_SEPARATOR_ROW_BYTES / 2u)

#if VIDEO_SEPARATOR_PLANE_BYTES > 0x800u
#error Separator padding exceeds one raster slice.
#endif

/* Initialise the display and its raster schedule after hardware_init().
 * Returns 0 if the raster schedule is invalid (red border). */
u8 video_init(void);
