#include "main.h"
#include "lib/hardware.h"
#include "lib/memory.h"

void main(void) {

	/* Firmware has to be disabled before moving the stack. The game
	 * never returns to BASIC; discard the inherited firmware stack.
	 */
	hardware_init();
	cpct_setStackLocation((void *)MEMORY_STACK_TOP);
	game_start();
	while (1) {}
}
