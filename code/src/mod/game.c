#include "mod/game.h"

#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/raster.h"
#include "lib/profile.h"
#include "lib/scroll.h"
#include "lib/player.h"
#include "lib/collision.h"
#include "lib/assets.h"

void game_start(void) {

	/* The disk asset payload still lives in underlying RAM at 4000h.
	 * Relocate it before separator_init or ASIC page connection.
	 */
	assets_init();

	if (!video_init()) {

		/* The video module signals configuration errors in the border. */
		while (1) {}
	}

	player_init();

	u8 frame = raster_get_frame();

	/* Align initial cadence even if the first frame has already elapsed. */
	if (frame & 1u)
		frame = raster_wait_update(frame);

#if NM2GX_PROFILE
	profile_init(frame);
#endif

	while (1) {

		frame = raster_wait_update(frame);

#if NM2GX_PROFILE
		profile_frame_begin(frame);
#endif

		/* Upload changed sprite halves early, before expensive edge work. */
		u8 movement = scroll_poll_input();
		u16 camera_x, camera_y;
		scroll_get_camera(&camera_x, &camera_y);
		movement = collision_resolve(movement,
			camera_x + PLAYER_FEET_X, camera_y + PLAYER_FEET_Y);
		player_update(movement, camera_x, camera_y);
		scroll_prepare(movement);

#if NM2GX_PROFILE
		profile_frame_end(frame);
#endif
	}
}
