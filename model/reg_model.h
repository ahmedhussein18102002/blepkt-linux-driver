/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BP_REG_MODEL_H
#define BP_REG_MODEL_H
#include "ble_bits.h"
#include "blepkt_regs.h"
struct bp_regs {
	bp_u32 status, mode, channel, seed, len, irq_enable, pending;
	bp_u32 outlen, crc, error;
	bp_u8 input[BP_MAX_FRAME], output[BP_MAX_FRAME];
};
void bp_regs_reset(struct bp_regs *r);
bp_u32 bp_regs_read(const struct bp_regs *r, bp_u32 offset);
/* true (1) means a new job was accepted; caller schedules completion. */
int bp_regs_write(struct bp_regs *r, bp_u32 offset, bp_u32 value);
void bp_regs_finish(struct bp_regs *r);
int bp_regs_irq(const struct bp_regs *r);
#endif
