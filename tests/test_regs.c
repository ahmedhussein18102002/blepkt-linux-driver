// SPDX-License-Identifier: GPL-2.0-or-later
#include <assert.h>
#include <stdio.h>
#include "reg_model.h"

int main(void)
{
	struct bp_regs r = {0};
	bp_regs_reset(&r);
	assert(bp_regs_read(&r, BP_ID) == BP_ID_VALUE);
	assert(bp_regs_read(&r, BP_SEED) == 0x555555);
	bp_regs_write(&r, BP_CHANNEL, 37);
	bp_regs_write(&r, BP_LEN, 5);
	bp_regs_write(&r, BP_INPUT, 0x4c420300);
	bp_regs_write(&r, BP_INPUT + 4, 0x45);
	assert(bp_regs_write(&r, BP_CONTROL, BP_START));
	assert(bp_regs_read(&r, BP_STATUS) == BP_BUSY);
	assert(!bp_regs_write(&r, BP_CONTROL, BP_START));
	bp_regs_write(&r, BP_LEN, 99);
	assert(bp_regs_read(&r, BP_LEN) == 5);
	assert(!bp_regs_read(&r, BP_OUTPUT));
	bp_regs_finish(&r);
	assert(bp_regs_read(&r, BP_STATUS) == BP_DONE);
	assert(bp_regs_read(&r, BP_OUT_LEN) == 8);
	assert(bp_regs_read(&r, BP_CRC) == 0x945073);
	assert(bp_regs_read(&r, BP_IRQ_STATUS) == 1 && !bp_regs_irq(&r));
	bp_regs_write(&r, BP_IRQ_ENABLE, 1);
	assert(bp_regs_irq(&r));
	bp_regs_write(&r, BP_IRQ_STATUS, 0);
	assert(bp_regs_irq(&r));
	bp_regs_write(&r, BP_IRQ_STATUS, 1);
	assert(!bp_regs_irq(&r) && bp_regs_read(&r, BP_STATUS) == BP_DONE);
	bp_regs_write(&r, BP_INPUT, bp_regs_read(&r, BP_OUTPUT));
	bp_regs_write(&r, BP_INPUT+4, bp_regs_read(&r, BP_OUTPUT+4));
	bp_regs_write(&r, BP_MODE, BP_DECODE);
	bp_regs_write(&r, BP_LEN, 8);
	assert(bp_regs_write(&r, BP_CONTROL, BP_START));
	bp_regs_finish(&r);
	assert(bp_regs_read(&r, BP_OUT_LEN) == 5);
	assert(bp_regs_read(&r, BP_OUTPUT) == 0x4c420300);
	assert(bp_regs_read(&r, BP_OUTPUT + 4) == 0x45);
	bp_regs_write(&r, BP_CHANNEL, 40);
	assert(bp_regs_write(&r, BP_CONTROL, BP_START));
	bp_regs_finish(&r);
	assert(bp_regs_read(&r, BP_STATUS) == (BP_DONE | BP_ERR));
	assert(bp_regs_read(&r, BP_ERROR) == BP_BAD_CONFIG);
	assert(!bp_regs_read(&r, BP_OUTPUT));
	assert(bp_regs_write(&r, BP_CONTROL, BP_START));
	bp_regs_write(&r, BP_CONTROL, BP_RESET);
	bp_regs_finish(&r);
	assert(!bp_regs_read(&r, BP_STATUS) && !bp_regs_irq(&r));
	assert(!bp_regs_read(&r, BP_OUTPUT));
	puts("Register state, IRQ mask/ack, BUSY lock, round trip, error and abort: PASS");
}
