#include "mod/game.h"

#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/raster.h"
#include "lib/profile.h"
#include "lib/scroll.h"
#include "lib/player.h"
#include "lib/enemy.h"
#include "lib/assets.h"

void game_start(void) {

	/* The disk asset payload still lives in underlying RAM at 4000h.
	 * Relocate it before separator_init or ASIC page connection.
	 */
	assets_init();
	enemy_init();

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

		/* Update the software sprite immediately after the frame is
		 * published, before keyboard, occlusion or edge work. This
		 * gives it the longest possible lead over the display beam. */
		u16 camera_x, camera_y;
		scroll_get_camera(&camera_x, &camera_y);
		enemy_tick(camera_x, camera_y);

		u8 movement = scroll_poll_input();
		u8 camera_movement = player_step(movement, camera_x, camera_y);
		scroll_prepare(camera_movement);

#if NM2GX_PROFILE
		profile_frame_end(frame);
#endif
	}
}
