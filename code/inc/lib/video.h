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

/* HUD experiment: 0 = original, 1 = split/interleaved, 2 = split/linear. */
#ifndef NM2GX_HUD_MODE
#define NM2GX_HUD_MODE 0
#endif

#if NM2GX_HUD_MODE < 0 || NM2GX_HUD_MODE > 2
#error NM2GX_HUD_MODE must be 0, 1 or 2.
#endif

#define VIDEO_HUD_BASE 0x8000u
#define VIDEO_HUD_SSA 0x2000u
#define VIDEO_HUD_SIZE (VIDEO_SCREEN_BYTES * VIDEO_HUD_HEIGHT)

#if VIDEO_HUD_SIZE > 0x800u
#error Linear HUD must fit within one 2 KB raster slice.
#endif

/* Allow adjustment of the experimental R9 interrupt by one scanline. */
#ifndef NM2GX_HUD_SWITCH_PRI
#define NM2GX_HUD_SWITCH_PRI (VIDEO_HUD_Y - 1u)
#endif

#if NM2GX_HUD_MODE == 2 && (NM2GX_HUD_SWITCH_PRI <= VIDEO_FRAME_BOTTOM_Y || NM2GX_HUD_SWITCH_PRI >= VIDEO_SCREEN_HEIGHT)
#error Invalid HUD R9 switch PRI.
#endif

/* Optional DMA2 one-shot interrupt to shorten the linear HUD wait. */
#ifndef NM2GX_HUD_DMA_TIMER
#define NM2GX_HUD_DMA_TIMER 0
#endif

#ifndef NM2GX_HUD_DMA_PAUSE
#define NM2GX_HUD_DMA_PAUSE 50u
#endif

#ifndef NM2GX_HUD_DMA_TRACE
#define NM2GX_HUD_DMA_TRACE 0
#endif

#if NM2GX_HUD_DMA_TIMER && NM2GX_HUD_MODE != 2
#error DMA HUD timing requires the linear HUD (mode 2).
#endif

#if NM2GX_HUD_DMA_TIMER && (NM2GX_HUD_DMA_PAUSE < 1 || NM2GX_HUD_DMA_PAUSE > 54)
#error DMA pause must leave a guard interval before VSYNC.
#endif

/* Four bytes of physical RAM immediately after the linear HUD. */
#define VIDEO_HUD_DMA_PROGRAM (VIDEO_HUD_BASE + VIDEO_HUD_SIZE)

#if NM2GX_HUD_DMA_TIMER && ((VIDEO_HUD_DMA_PROGRAM & 1u) || VIDEO_HUD_SIZE + 4u > 0x800u)
#error DMA words must be aligned and fit after the HUD in the same raster slice.
#endif

/* Optional scrolling test; stable static frame remains the fallback. */
#ifndef NM2GX_SCROLL_TEST
#define NM2GX_SCROLL_TEST 0
#endif

#if NM2GX_SCROLL_TEST && NM2GX_HUD_MODE != 2
#error Scrolling test requires the linear HUD (mode 2).
#endif

/* Test a one-character right inset using R1, matching SSCR's left mask.
 * Keep VIDEO_SCREEN_BYTES at 80: the linear HUD always uses R1=40.
 */
#ifndef NM2GX_SCROLL_SYMMETRIC
#define NM2GX_SCROLL_SYMMETRIC 0
#endif

#if NM2GX_SCROLL_SYMMETRIC && !NM2GX_SCROLL_TEST
#error Symmetric scrolling requires NM2GX_SCROLL_TEST.
#endif

#define VIDEO_HUD_CRTC_CHARS (VIDEO_SCREEN_BYTES / 2u)

#if NM2GX_SCROLL_SYMMETRIC
#define VIDEO_SCROLL_CRTC_CHARS (VIDEO_HUD_CRTC_CHARS - 1u)
#else
#define VIDEO_SCROLL_CRTC_CHARS VIDEO_HUD_CRTC_CHARS
#endif

#define VIDEO_SCROLL_BYTES (VIDEO_SCROLL_CRTC_CHARS * 2u)

/* Fixed separator experiment. Initialise physical RAM before paging in
 * the ASIC. One 80-byte character row is selected, with a padded row
 * on each side to tolerate the old fine scroll and width at the split.
 */
#ifndef NM2GX_STATIONARY_SEPARATOR
#define NM2GX_STATIONARY_SEPARATOR 0
#endif

#ifndef NM2GX_SEPARATOR_TRACE
#define NM2GX_SEPARATOR_TRACE 0
#endif

#if NM2GX_STATIONARY_SEPARATOR && !NM2GX_SCROLL_TEST
#error Fixed separator experiment requires the scrolling test.
#endif

#define VIDEO_SEPARATOR_RAM 0x4000u
#define VIDEO_SEPARATOR_ROW_BYTES VIDEO_SCREEN_BYTES
#define VIDEO_SEPARATOR_PLANE_BYTES (3u * VIDEO_SEPARATOR_ROW_BYTES)
#define VIDEO_SEPARATOR_SSA (0x1000u + VIDEO_SEPARATOR_ROW_BYTES / 2u)

#if VIDEO_SEPARATOR_PLANE_BYTES > 0x800u
#error Separator padding exceeds one raster slice.
#endif

/* Begin the frame from the existing padded separator RAM, then split
 * to the camera's circular VRAM address at the end of scanline 7.
 */
#ifndef NM2GX_FIXED_TOP
#define NM2GX_FIXED_TOP 0
#endif

#if NM2GX_FIXED_TOP && !NM2GX_STATIONARY_SEPARATOR
#error Fixed top requires the stationary separator experiment.
#endif

/* First separator scanlines form a rail; the HUD transition remains
 * black once the existing PRI at 168 is serviced.
 */
#ifndef NM2GX_BOTTOM_RAIL
#define NM2GX_BOTTOM_RAIL 0
#endif

#if NM2GX_BOTTOM_RAIL && (!NM2GX_FIXED_TOP || !NM2GX_SCROLL_SYMMETRIC)
#error Bottom rail requires the fixed top and symmetric scrolling.
#endif

#ifndef NM2GX_ISO_FLOOR
#define NM2GX_ISO_FLOOR 0
#endif

#if NM2GX_ISO_FLOOR && (!NM2GX_FIXED_TOP || !NM2GX_SCROLL_SYMMETRIC)
#error Isometric floor requires fixed top and symmetric scrolling.
#endif

#ifndef NM2GX_ISO_SCROLL_XY
#define NM2GX_ISO_SCROLL_XY 0
#endif

#if NM2GX_ISO_SCROLL_XY && !NM2GX_ISO_FLOOR
#error XY streaming requires the isometric floor experiment.
#endif

/* Initialise the display and its raster schedule after hardware_init().
 * Returns 0 if the raster schedule is invalid (red border). */
u8 video_init(void);
