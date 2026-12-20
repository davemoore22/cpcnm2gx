#include "lib/profile.h"

#if NM2GX_PROFILE

#include "lib/raster.h"

#define PROFILE_WARNING_FRAMES 25u
#define PROFILE_WARNING_COLOUR cpctm_asicColor(15, 0, 0)

/* Private State */
static u8 g_previous_frame;
static u8 g_warning_remaining;

/* Public State (debugger-readable). */
profile_stats_t g_profile_stats;

/* Private Functions */

static void profile_warn(void) {

	/* Change the hardware only when the warning first becomes visible. */
	if (!g_warning_remaining)
		cpct_asicSetBorder(PROFILE_WARNING_COLOUR);

	g_warning_remaining = PROFILE_WARNING_FRAMES;
}

/* Public Functions */

void profile_init(u8 frame) {

	g_previous_frame = frame;
	g_warning_remaining = 0;

	g_profile_stats.overruns = 0;
	g_profile_stats.skipped_frames = 0;
	g_profile_stats.max_elapsed_frames = 0;

	cpct_asicSetBorder(0);
}

void profile_frame_begin(u8 frame) {

	/* Unsigned subtraction handles the raster counter wrapping at 255. */
	u8 elapsed = (u8)(frame - g_previous_frame);

	g_previous_frame = frame;

	if (elapsed > RASTER_FRAMES_PER_UPDATE) {

		g_profile_stats.skipped_frames += (u16)(elapsed - RASTER_FRAMES_PER_UPDATE);
		profile_warn();

	} else if (g_warning_remaining) {

		if (elapsed >= g_warning_remaining) {

			g_warning_remaining = 0;
			cpct_asicSetBorder(0);

		} else {

			g_warning_remaining -= elapsed;
		}
	}
}

void profile_frame_end(u8 frame) {

	/* Read the ISR-owned counter once, after the foreground work. */
	u8 elapsed = (u8)(raster_get_frame() - frame);

	/* At 25 Hz one crossed refresh is within the update budget.
	 * Crossing the second means we missed our scheduled commit.
	 */
	if (elapsed > g_profile_stats.max_elapsed_frames)
		g_profile_stats.max_elapsed_frames = elapsed;

	if (elapsed >= RASTER_FRAMES_PER_UPDATE) {
		++g_profile_stats.overruns;
		profile_warn();
	}
}

#endif
