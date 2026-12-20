#include "mod/game.h"

#include "lib/hardware.h"
#include "lib/raster.h"

void game_start(void) {

	hardware_init();
	raster_init();

	u8 frame = raster_get_frame();

	while (1) {

		frame = raster_wait_frame(frame);

		/* Future game update */

		/* Future display update */
	}
}