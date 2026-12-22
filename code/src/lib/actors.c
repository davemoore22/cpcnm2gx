#include "lib/actors.h"
#include "lib/hardware.h"
#include "lib/video.h"

#if ACTOR_COUNT != 9
#error Update the Z80 sort bound for a different actor count
#endif
#if ACTOR_COUNT > ASIC_SPRITE_COUNT
#error Actor count exceeds the ASIC sprite budget
#endif
#if VIDEO_PLAYFIELD_X != 8 || VIDEO_PLAYFIELD_Y != 8 || VIDEO_PLAYFIELD_WIDTH != 304 || VIDEO_PLAYFIELD_HEIGHT != 160
#error Update the Z80 sprite clipping bounds and offsets for this playfield
#endif

actor_t g_actors[ACTOR_COUNT];
static actor_t *g_order[ACTOR_COUNT];

/* Pattern RAM belongs to the slot. A new occupant often has the
 * same body, and sometimes the same head, as the previous occupant. */
typedef struct {
	const u8 *head, *body;
	u8 mask[8];
} slot_t;
static slot_t g_slots[ACTOR_COUNT];

/* Insertion sort on actor pointers, moving only entries which actually
 * crossed. Compare the full 16-bit feet Y, including across line 255. */
#ifdef __SDCC
void actors_sort(void) __naked {
	__asm
		push ix
		ld ix, #_g_order+2
		ld b, #1
	 nm2gx_sort_next:
		push ix
		ld c, b
		ld l, 0(ix)
		ld h, 1(ix)
		inc hl
		inc hl
		ld e, (hl)
		inc hl
		ld d, (hl)
	 nm2gx_sort_compare:
		ld l, -2(ix)
		ld h, -1(ix)
		inc hl
		inc hl
		ld a, (hl)
		sub e
		inc hl
		ld a, (hl)
		sbc a, d
		jr nc, nm2gx_sort_done
		/* Strict comparison preserves the previous order on ties. */
		ld l, 0(ix)
		ld h, 1(ix)
		ld a, -2(ix)
		ld 0(ix), a
		ld a, -1(ix)
		ld 1(ix), a
		ld -2(ix), l
		ld -1(ix), h
		dec ix
		dec ix
		dec c
		jr nz, nm2gx_sort_compare
	 nm2gx_sort_done:
		pop ix
		inc ix
		inc ix
		inc b
		ld a, b
		cp #9
		jr c, nm2gx_sort_next
		pop ix
		ret
	__endasm;
}
#else
void actors_sort(void) {
	/* Stable insertion sort. Slot zero wins overlaps. Equal feet Y
	 * retain the previous order, even when a pair moves together. */
	for (u8 i = 1; i < ACTOR_COUNT; ++i) {
		actor_t *a = g_order[i];
		u8 j = i;
		while (j && g_order[j - 1]->world_y < a->world_y) {
			g_order[j] = g_order[j - 1];
			--j;
		}
		g_order[j] = a;
	}
}

#endif

#ifdef __SDCC
static u8 update_mask(const u8 *next, u8 *prev) __naked {
	(void)next;
	(void)prev;
	__asm
		/* HL = actor mask, DE = slot cache. Bit 0 marks row 0. */
		ld bc, #0x0800
	 nm2gx_mask_diff:
		ld a, (de)
		xor (hl)
		add a, #255
		rr c
		ld a, (hl)
		ld (de), a
		inc hl
		inc de
		djnz nm2gx_mask_diff
		ld a, c
		ret
	__endasm;
}
#else
static u8 update_mask(const u8 *next, u8 *prev) {
	u8 dirty = 0;
	for (u8 row = 0; row < 8; ++row) {
		if (next[row] != prev[row])
			dirty |= 1u << row;
		prev[row] = next[row];
	}
	return dirty;
}

static void draw_body(volatile u8 *dst, const slot_t *slot, u8 dirty) {
	const u8 *src = slot->body;
	const u8 *mask = slot->mask;
	if (dirty == 255 && !(mask[0] | mask[1] | mask[2] | mask[3] |
			      mask[4] | mask[5] | mask[6] | mask[7])) {
		cpct_memcpy((void *)dst, src, 128);
		return;
	}
	do {
		if (dirty & 1u) {
			if (*mask)
				hardware_mask_sprite_row(dst, src, *mask);
			else
				cpct_memcpy((void *)dst, src, 16);
		}
		mask++;
		src += 16;
		dst += 16;
		dirty >>= 1;
	} while (dirty);
}

#endif

#ifdef __SDCC
/* The display deadline is tightest on turns. Keep the ordered actor in
 * IX and the physical slot cache in IY. Unmasked rows use direct LDIs.
 * Check these layouts when changing actor_t, slot_t or the SDCC ABI. */
typedef char check_actor_layout[sizeof(actor_t) == 16 ? 1 : -1];
typedef char check_slot_layout[sizeof(slot_t) == 12 ? 1 : -1];
static u16 g_left, g_top;

void actors_present(u16 camera_x, u16 camera_y) __naked {
	(void)camera_x;
	(void)camera_y;
	__asm
		push ix
		ld bc, #16
		add hl, bc
		ld (_g_left), hl
		ex de, hl
		dec bc
		add hl, bc
		ld (_g_top), hl
		ld iy, #_g_slots
		/* B = pattern page, C = attribute offset. */
		ld bc, #0x4000
	 nm2gx_actor:
		push bc
		ld a, c
		rrca
		rrca
		ld e, a
		ld d, #0
		ld hl, #_g_order
		add hl, de
		ld e, (hl)
		inc hl
		ld d, (hl)
		push de
		pop ix

		/* Clip unsigned top-left relative positions to 288 x 144. */
		ld l, 2(ix)
		ld h, 3(ix)
		ld de, (_g_top)
		or a
		sbc hl, de
		ld a, h
		or a
		jr nz, nm2gx_hide
		ld a, l
		cp #145
		jr nc, nm2gx_hide
		add a, #8
		ld b, a
		ld l, 0(ix)
		ld h, 1(ix)
		ld de, (_g_left)
		or a
		sbc hl, de
		ld a, l
		sub #33
		ld a, h
		sbc a, #1
		jr c, nm2gx_visible
	 nm2gx_hide:
		ld h, #0x60
		ld l, c
		set 2, l
		ld (hl), #0
		jp nm2gx_advance

	 nm2gx_visible:
		ld de, #8
		add hl, de
		add hl, hl
		ex de, hl
		ld h, #0x60
		ld l, c
		ld (hl), e
		inc l
		ld (hl), d
		inc l
		ld (hl), b
		pop bc
		push bc
		ld l, 4(ix)
		ld h, 5(ix)
		ld a, l
		cp 0(iy)
		jr nz, nm2gx_head
		ld a, h
		cp 1(iy)
		jr z, nm2gx_body
	 nm2gx_head:
		ld 0(iy), l
		ld 1(iy), h
		ld d, b
		ld e, #0
		/* HL and DE advance by 128. LDI's count is unused. */
		call nm2gx_copy_half

	 nm2gx_body:
		push iy
		pop hl
		ld de, #4
		add hl, de
		ex de, hl
		push ix
		pop hl
		ld bc, #8
		add hl, bc
		call _update_mask
		ld c, a
		ld l, 6(ix)
		ld h, 7(ix)
		ld a, l
		cp 2(iy)
		jr nz, nm2gx_replace
		ld a, h
		cp 3(iy)
		jr nz, nm2gx_replace
		ld a, c
		or a
		jr z, nm2gx_show
		jr nm2gx_draw
	 nm2gx_replace:
		ld 2(iy), l
		ld 3(iy), h
		ld a, #255
	 nm2gx_draw:
		/* A = dirty rows, HL = body source, DE = ASIC body. */
		pop bc
		push bc
		ld d, b
		ld e, #128
		push iy
		pop ix
		cp #255
		jr nz, nm2gx_row
		ld a, 4(ix)
		or 5(ix)
		or 6(ix)
		or 7(ix)
		or 8(ix)
		or 9(ix)
		or 10(ix)
		or 11(ix)
		jr nz, nm2gx_masked
		call nm2gx_copy_half
		jr nm2gx_show
	 nm2gx_masked:
		ld a, #255
	 nm2gx_row:
		srl a
		push af
		jr nc, nm2gx_skip
		ld a, 4(ix)
		or a
		jr nz, nm2gx_masked_row
		call nm2gx_copy_row
		jr nm2gx_row_done
	 nm2gx_masked_row:
		/* Preserve both addresses across the callee-cleaned mask call. */
		push hl
		push de
		ex de, hl
		push af
		inc sp
		call _hardware_mask_sprite_row
		pop de
		pop hl
	 nm2gx_skip:
		ld bc, #16
		add hl, bc
		ex de, hl
		add hl, bc
		ex de, hl
	 nm2gx_row_done:
		inc ix
		pop af
		jr nz, nm2gx_row
	 nm2gx_show:
		pop bc
		push bc
		ld h, #0x60
		ld l, c
		set 2, l
		ld (hl), #9
	 nm2gx_advance:
		ld de, #12
		add iy, de
		pop bc
		inc b
		ld a, c
		add a, #8
		ld c, a
		cp #72
		jp c, nm2gx_actor
		pop ix
		ret

		/* Eight unrolled rows per half. The last call falls through. */
	 nm2gx_copy_half:
		call nm2gx_copy_four
	 nm2gx_copy_four:
		call nm2gx_copy_two
	 nm2gx_copy_two:
		call nm2gx_copy_row
	 nm2gx_copy_row:
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ldi
		ret
	__endasm;
}
#else
void actors_present(u16 camera_x, u16 camera_y) {
	u16 left = camera_x + VIDEO_PLAYFIELD_X + 8u;
	u16 top = camera_y + 15u;
	volatile u8 *attr = ASIC_SPRITE_ATTR;
	volatile u8 *pattern = ASIC_SPRITE_PATTERN;
	slot_t *slot = g_slots;
	for (u8 i = 0; i < ACTOR_COUNT; ++i) {
		actor_t *a = g_order[i];
		u16 x = a->world_x - left;
		u16 y = a->world_y - top;
		if (x <= VIDEO_PLAYFIELD_WIDTH - 16u && y <= VIDEO_PLAYFIELD_HEIGHT - 16u) {
			x = (x + VIDEO_PLAYFIELD_X) * 2u;
			attr[0] = (u8)x;
			attr[1] = (u8)(x >> 8);
			attr[2] = (u8)(y + VIDEO_PLAYFIELD_Y);
			if (a->head != slot->head) {
				cpct_memcpy((void *)pattern, a->head, 128);
				slot->head = a->head;
			}
			u8 dirty = update_mask(a->mask, slot->mask);
			if (a->body != slot->body) {
				slot->body = a->body;
				dirty = 255;
			}
			if (dirty)
				draw_body(pattern + 128, slot, dirty);
			attr[ASIC_SPRITE_MAG_OFFSET] = 0x09;
		} else {
			attr[ASIC_SPRITE_MAG_OFFSET] = 0;
		}
		++slot;
		attr += ASIC_SPRITE_ATTR_STRIDE;
		pattern += 256;
	}
}

#endif

void actors_init(void) {
	for (u8 i = 0; i < ACTOR_COUNT; ++i) {
		g_order[i] = &g_actors[i];
		g_slots[i].head = g_slots[i].body = 0;
		ASIC_SPRITE_ATTR[i * ASIC_SPRITE_ATTR_STRIDE + 3] = 0;
	}
	actors_sort();
	actors_present(0, 0);
}
