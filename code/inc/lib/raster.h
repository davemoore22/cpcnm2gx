#pragma once

/* System Includes */
#include <cpctelera.h>

/* Public Functions */
void raster_init(void);

u8 raster_get_frame(void);
u8 raster_wait_frame(u8 previous);