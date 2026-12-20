#pragma once

#include <cpctelera.h>

/* Temporary hardware scrolling diagnostic.
 * Initialise the whole circular VRAM buffer once, then use no CPU rendering
 * during movement. Only the linear HUD remains stationary in this test.
 */
void scroll_init(void);

/* Foreground: sample cursor keys and joystick, publish one movement request. */
void scroll_poll_input(void);

/* Interrupt context: commit one requested movement and restore SSCR at VSYNC.
 * Called only after R9 and the linear HUD timing have been restored.
 */
void scroll_commit(void);

/* CRTC word address of the current camera; used as SSA with a fixed top. */
u16 scroll_get_crtc_start(void);
