#pragma once

#include <cpctelera.h>

/* Initialise the camera and initial streamed floor. */
void scroll_init(void);

/* Screen-space directions; diagonals combine one horizontal and vertical. */
#define SCROLL_STEP 2u
#define SCROLL_LEFT  0x01u
#define SCROLL_RIGHT 0x02u
#define SCROLL_UP    0x04u
#define SCROLL_DOWN  0x08u

/* Sample player input, cancelling opposing directions. Camera limits
 * deliberately do not restrict player movement. */
u8 scroll_poll_input(void);

/* Resolve a desired camera origin to one legal camera step. */
u8 scroll_follow(u16 target_x, u16 target_y);

/* Prepare incoming edges and publish the camera movement. */
void scroll_prepare(u8 request);

/* Interrupt context: restore SSCR at every VSYNC; commit movement on game tick boundaries.
 * Called only after R9 and the linear HUD timing have been restored.
 */
void scroll_commit(void);

/* CRTC word address of the current camera; used as SSA with a fixed top. */
u16 scroll_get_crtc_start(void);

/* Foreground camera origin, in projected world pixels. Read at the
 * published game boundary, before preparing the next movement.
 */
void scroll_get_camera(u16 *x, u16 *y);
