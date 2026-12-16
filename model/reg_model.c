// SPDX-License-Identifier: GPL-2.0-or-later
#include "reg_model.h"

void bp_regs_reset(struct bp_regs *r)
{
	/* Data RAM is unspecified after reset. Never publish stale output. */
	r->status = r->mode = r->channel = r->len = 0;
	r->seed = 0x555555;
	r->irq_enable = r->pending = r->outlen = r->crc = r->error = 0;
}

bp_u32 bp_regs_read(const struct bp_regs *r, bp_u32 offset)
{
	bp_u32 i, v = 0;

	if (offset & 3)
		return 0;
	switch (offset) {
	case BP_ID: return BP_ID_VALUE;
	case BP_STATUS: return r->status;
	case BP_MODE: return r->mode;
	case BP_CHANNEL: return r->channel;
	case BP_SEED: return r->seed;
	case BP_LEN: return r->len;
	case BP_IRQ_ENABLE: return r->irq_enable;
	case BP_IRQ_STATUS: return r->pending;
	case BP_OUT_LEN: return r->outlen;
	case BP_CRC: return r->crc;
	case BP_ERROR: return r->error;
	default:
		if (offset >= BP_OUTPUT && offset < BP_OUTPUT + BP_MAX_FRAME &&
		    r->status == BP_DONE)
			for (i = 0; i < 4 && offset - BP_OUTPUT + i < r->outlen; i++)
				v |= (bp_u32)r->output[offset - BP_OUTPUT + i] << (8 * i);
		return v;
	}
}

int bp_regs_write(struct bp_regs *r, bp_u32 offset, bp_u32 value)
{
	bp_u32 i;

	if (offset & 3)
		return 0;
	if (offset == BP_CONTROL && (value & BP_RESET)) {
		bp_regs_reset(r);
		return 0;
	}
	if (offset == BP_IRQ_ENABLE) {
		r->irq_enable = value & BP_IRQ;
		return 0;
	}
	if (offset == BP_IRQ_STATUS) {
		r->pending &= ~(value & BP_IRQ);
		return 0;
	}
	if (r->status & BP_BUSY)
		return 0;
	switch (offset) {
	case BP_CONTROL:
		if (value & BP_START) {
			r->status = BP_BUSY;
			r->pending = r->outlen = r->crc = r->error = 0;
			return 1;
		}
		break;
	case BP_MODE: r->mode = value; break;
	case BP_CHANNEL: r->channel = value; break;
	case BP_SEED: r->seed = value; break;
	case BP_LEN: r->len = value; break;
	default:
		if (offset >= BP_INPUT && offset < BP_INPUT + BP_MAX_FRAME)
			for (i = 0; i < 4; i++)
				r->input[offset - BP_INPUT + i] = value >> (8 * i);
	}
	return 0;
}

void bp_regs_finish(struct bp_regs *r)
{
	if (!(r->status & BP_BUSY))
		return;
	r->error = bp_process(r->mode, r->channel, r->seed, r->input,
			      r->len, r->output, &r->outlen, &r->crc);
	r->status = BP_DONE | (r->error ? BP_ERR : 0);
	r->pending = BP_IRQ;
}

int bp_regs_irq(const struct bp_regs *r)
{
	return !!(r->pending & r->irq_enable);
}
