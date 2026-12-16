// SPDX-License-Identifier: GPL-2.0-or-later
#include "ble_bits.h"

bp_u32 bp_crc(const bp_u8 *p, bp_u32 n, bp_u32 init)
{
	bp_u32 reg = init & 0xffffffu, i, b;

	for (i = 0; i < n; i++)
		for (b = 0; b < 8; b++) {
			bp_u32 feedback = ((reg >> 23) ^ (p[i] >> b)) & 1;
			reg = ((reg << 1) & 0xffffffu) ^
			      (feedback ? 0x65bu : 0);
		}
	return reg;
}

void bp_crc_bytes(bp_u32 crc, bp_u8 *out)
{
	bp_u32 i, b;

	/* The first wire bit is register bit 23, stored in byte 0 bit 0. */
	for (i = 0; i < 3; i++) {
		out[i] = 0;
		for (b = 0; b < 8; b++)
			out[i] |= ((crc >> (23 - 8 * i - b)) & 1) << b;
	}
}

void bp_whiten(bp_u8 *p, bp_u32 n, bp_u32 channel)
{
	bp_u32 lfsr = 0x40u | channel, i, b;

	for (i = 0; i < n; i++)
		for (b = 0; b < 8; b++) {
			bp_u32 bit = lfsr & 1;
			p[i] ^= bit << b;
			lfsr = (lfsr >> 1) ^ (bit ? 0x44u : 0);
		}
}

bp_u32 bp_process(bp_u32 mode, bp_u32 channel, bp_u32 init,
		  const bp_u8 *in, bp_u32 n, bp_u8 *out,
		  bp_u32 *outlen, bp_u32 *crc)
{
	bp_u32 i, pdu;
	bp_u8 wire[3];

	*outlen = 0;
	*crc = 0;
	if (channel > 39 || init > 0xffffffu ||
	    (mode == BP_ENCODE && n > BP_MAX_PDU) ||
	    (mode == BP_DECODE && (n < 3 || n > BP_MAX_FRAME)) ||
	    mode > BP_DECODE)
		return BP_BAD_CONFIG;
	for (i = 0; i < n; i++)
		out[i] = in[i];
	if (mode == BP_ENCODE) {
		*crc = bp_crc(in, n, init);
		bp_crc_bytes(*crc, out + n);
		*outlen = n + 3;
		bp_whiten(out, *outlen, channel);
	} else {
		bp_whiten(out, n, channel);
		pdu = n - 3;
		*crc = bp_crc(out, pdu, init);
		bp_crc_bytes(*crc, wire);
		for (i = 0; i < 3; i++)
			if (wire[i] != out[pdu + i])
				return BP_BAD_CRC;
		*outlen = pdu;
	}
	return BP_OK;
}
