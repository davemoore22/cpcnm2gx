#include "mod/game.h"

#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/raster.h"
#include "lib/profile.h"
#include "lib/scroll.h"

void game_start(void) {

	hardware_init();

	if (!video_init()) {

		/* The video module signals configuration errors in the border. */
		while (1) {}
	}

	u8 frame = raster_get_frame();

#if NM2GX_UPDATE_DIVISOR == 2
	/* Align initial cadence even if the first frame has already elapsed. */
	if (frame & 1u)
		frame = raster_wait_update(frame);
#endif

#if NM2GX_PROFILE
	profile_init(frame);
#endif

	while (1) {

		frame = raster_wait_update(frame);

#if NM2GX_PROFILE
		profile_frame_begin(frame);
#endif

		/* Future game update */
#if NM2GX_SCROLL_TEST
		scroll_poll_input();
#endif

		/* Future display update */

#if NM2GX_PROFILE_FORCE_OVERRUN
		/* Deliberately cross two frame boundaries once every 64 frames.
		 * Keep the original frame value so diagnostics see the delay. */
		if (!(frame & 63u)) {

			u8 delayed = raster_wait_frame(frame);
			(void)raster_wait_frame(delayed);
		}
#endif

#if NM2GX_PROFILE
		profile_frame_end(frame);
#endif
	}
}
