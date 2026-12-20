#pragma once

/* System Includes */
#include <cpctelera.h>

/* Number of 50 Hz raster frames per game update. Must divide the
 * 8-bit frame-counter period so the cadence is unchanged on wrap.
 */
#ifndef NM2GX_UPDATE_DIVISOR
#define NM2GX_UPDATE_DIVISOR 1
#endif

#if NM2GX_UPDATE_DIVISOR != 1 && NM2GX_UPDATE_DIVISOR != 2
#error NM2GX_UPDATE_DIVISOR must be 1 (50 Hz) or 2 (25 Hz).
#endif

/* Called from interrupt context; must return before the next PRI. */
typedef void (*raster_callback_t)(void);

typedef struct {
	u8 line;
	raster_callback_t callback;
} raster_event_t;

/*
 * Install a fixed, ascending event table (nonzero, unique PRI lines).
 * The table and all callbacks must remain accessible with the ASIC paged in.
 * Its last event completes the frame; the next interrupt starts the table again.
 * Call once at startup, after hardware_init(). Returns 0 for an invalid table.
 */
u8 raster_init(const raster_event_t *events, u8 count);

u8 raster_get_frame(void);
u8 raster_wait_frame(u8 previous);


/* Wait for the next scheduled game tick, not merely the next raster frame.
 * At 25 Hz only even frame numbers are update/commit boundaries.
 */
u8 raster_wait_update(u8 previous);
