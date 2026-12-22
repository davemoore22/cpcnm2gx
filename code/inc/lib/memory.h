#pragma once

/* All addresses are CPU addresses. Stack grows down from STACK_TOP.
 * 0000-03FF stays reserved for vectors and low system scratch.
 * 0400-07FF is linker-owned mutable data; 0800-0FFF is stack.
 * 1000-3FFF is executable resident code.
 * 4000-7FFF is temporarily an asset payload at load time only.
 * Once assets_init() returns the ASIC may be mapped permanently.
 */
#define MEMORY_DATA_BASE    0x0400u
#define MEMORY_DATA_LIMIT   0x0800u
#define MEMORY_STACK_TOP    0x1000u
#define MEMORY_CODE_BASE    0x1000u
#define MEMORY_CODE_LIMIT   0x4000u
#define MEMORY_PAYLOAD_BASE 0x4000u
#define MEMORY_PAYLOAD_LIMIT 0x8000u

/* 8000-877F is linear HUD and 8780-8783 DMA timer.
 * 8784-87FF reserved. 8800-A87F fixed asset storage.
 * A880-ABFF reserved, AC00-AFFF collision footprint table.
 * B000-B7FF coarse occlusion, B800-BFFF available.
 * C000-FFFF is the scrolling video ring.
 */
#define MEMORY_ASSET_BASE   0x8800u
#define MEMORY_ASSET_LIMIT  0xA880u
#define MEMORY_WORLD_BASE   0xA880u
#define MEMORY_WORLD_LIMIT  0xC000u
#define MEMORY_COLLISION_BASE 0xAC00u
#define MEMORY_OCCLUSION_BASE 0xB000u
