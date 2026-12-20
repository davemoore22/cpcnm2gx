#include "lib/raster.h"
#include "lib/hardware.h"

/* Private State */
static const raster_event_t *g_raster_first;
static const raster_event_t *g_raster_current;
static const raster_event_t *g_raster_end;
static volatile u8 g_raster_frame;

/* Private Functions */

static void raster_interrupt(void) {

	const raster_event_t *event = g_raster_current;
	const raster_event_t *next = event + 1;
	u8 frame_end = (next == g_raster_end);

	if (frame_end)
		next = g_raster_first;

	/* Arm the next interrupt before executing the current action. */
	ASIC_PRI = next->line;
	g_raster_current = next;

	event->callback();

	/* Publish the new frame only after its final callback has finished. */
	if (frame_end)
		++g_raster_frame;
}

/* Public Functions */

u8 raster_init(const raster_event_t *events, u8 count) {

	/* Validate the schedule before touching the hardware. */
	if (!events || !count)
		return 0;

	u8 previous = 0;

	for (u8 i = 0; i < count; ++i) {

		if (events[i].line <= previous || !events[i].callback)
			return 0;

		previous = events[i].line;
	}

	g_raster_first = events;
	g_raster_current = events;
	g_raster_end = events + count;
	g_raster_frame = 0;

	cpct_waitVSYNCStart();

	ASIC_PRI = g_raster_current->line;

	cpct_setInterruptHandler(raster_interrupt);

	return 1;
}

u8 raster_get_frame(void) {

	return g_raster_frame;
}

u8 raster_wait_frame(u8 previous) {

	u8 current;

	do {
		current = g_raster_frame;
	} while (current == previous);

	return current;
}


u8 raster_wait_update(u8 previous) {

#if NM2GX_UPDATE_DIVISOR == 2
	u8 frame = previous;

	/* Skip intermediate odd frames; if late, resume at the latest
	 * available even boundary rather than running catch-up updates.
	 */
	do {
		frame = raster_wait_frame(frame);
	} while (frame & 1u);

	return frame;
#else
	return raster_wait_frame(previous);
#endif
}
