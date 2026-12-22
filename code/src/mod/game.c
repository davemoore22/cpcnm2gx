#include "mod/game.h"

#include "lib/hardware.h"
#include "lib/video.h"
#include "lib/raster.h"
#include "lib/profile.h"
#include "lib/scroll.h"
#include "lib/player.h"
#include "lib/actors.h"
#include "lib/enemy.h"
#include "lib/assets.h"
#include "lib/collision.h"

void game_start(void) {

	/* The disk asset payload still lives in underlying RAM at 4000h.
	 * Relocate it before separator_init or ASIC page connection.
	 */
	assets_init();
	collision_init();

	if (!video_init()) {

		/* The video module signals configuration errors in the border. */
		while (1) {}
	}

	player_init();
	enemy_init();
	actors_init();

	u8 frame = raster_get_frame();

	/* Align initial cadence even if the first frame has already elapsed. */
	if (frame & 1u)
		frame = raster_wait_update(frame);

#if NM2GX_PROFILE == 1
	profile_init(frame);
#endif

	while (1) {

		frame = raster_wait_update(frame);

#if NM2GX_PROFILE == 1
		profile_frame_begin(frame);
#elif NM2GX_PROFILE == 2
		cpct_asicSetBorder(cpctm_asicColor(15, 0, 15));
#endif

		/* Present the sorted actors against the committed camera
		 * early, before keyboard, occlusion or hidden edge work. */
		u16 camera_x, camera_y;
		scroll_get_camera(&camera_x, &camera_y);
		actors_present(camera_x, camera_y);

#if NM2GX_PROFILE == 2
		cpct_asicSetBorder(cpctm_asicColor(0, 15, 15));
#endif

		u8 movement = scroll_poll_input();
		u8 camera_movement = player_step(movement);
#if NM2GX_PROFILE == 2
		cpct_asicSetBorder(cpctm_asicColor(0, 15, 0));
#endif
		scroll_prepare(camera_movement);

		/* Prepare AI only after publishing the camera movement.
		 * Presentation on the next tick uses the same committed camera. */
#if NM2GX_PROFILE == 2
		cpct_asicSetBorder(cpctm_asicColor(0, 0, 15));
#endif
		u16 target_x, target_y;
		player_get_position(&target_x, &target_y);
		enemy_step(target_x, target_y);
		actors_sort();

#if NM2GX_PROFILE == 1
		profile_frame_end(frame);
#elif NM2GX_PROFILE == 2
		cpct_asicSetBorder(0);
#endif
	}
}
