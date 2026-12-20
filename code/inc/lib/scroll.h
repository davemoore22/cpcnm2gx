#pragma once

#include <cpctelera.h>

/* Initialise the scrolling diagnostic or streamed floor. */
void scroll_init(void);

/* Foreground: sample input, prepare incoming floor line if enabled,
 * then publish one movement request. */
void scroll_poll_input(void);

/* Interrupt context: restore SSCR at every VSYNC; commit movement on game tick boundaries.
 * Called only after R9 and the linear HUD timing have been restored.
 */
void scroll_commit(void);

/* CRTC word address of the current camera; used as SSA with a fixed top. */
u16 scroll_get_crtc_start(void);
