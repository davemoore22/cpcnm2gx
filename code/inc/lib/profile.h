#pragma once

#include <cpctelera.h>

/* Override this from cfg/build_config.mk or the make command line. */
#ifndef NM2GX_PROFILE
#define NM2GX_PROFILE 0
#endif

#if NM2GX_PROFILE

typedef struct {
	u16 overruns;          /* Updates which reached their next game tick. */
	u16 skipped_frames;    /* Extra 50 Hz frames beyond the expected cadence. */
	u8 max_elapsed_frames; /* Largest number of 50 Hz boundaries crossed. */
} profile_stats_t;

/* Foreground-owned counters, available to the emulator debugger. */
extern profile_stats_t g_profile_stats;

void profile_init(u8 frame);
void profile_frame_begin(u8 frame);
void profile_frame_end(u8 frame);

#endif
