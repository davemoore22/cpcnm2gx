#pragma once

#include <cpctelera.h>

/* Override these from cfg/build_config.mk or the make command line. */
#ifndef NM2GX_PROFILE
#define NM2GX_PROFILE 0
#endif

#ifndef NM2GX_PROFILE_FORCE_OVERRUN
#define NM2GX_PROFILE_FORCE_OVERRUN 0
#endif

#if NM2GX_PROFILE_FORCE_OVERRUN && !NM2GX_PROFILE
#error Forced overrun testing requires NM2GX_PROFILE.
#endif

#if NM2GX_PROFILE

typedef struct {
	u16 overruns;          /* Updates which reached the next frame boundary. */
	u16 skipped_frames;    /* Frame starts skipped by the foreground loop. */
	u8 max_elapsed_frames; /* Largest number of boundaries crossed in an update. */
} profile_stats_t;

/* Foreground-owned counters, available to the emulator debugger. */
extern profile_stats_t g_profile_stats;

void profile_init(u8 frame);
void profile_frame_begin(u8 frame);
void profile_frame_end(u8 frame);

#endif
