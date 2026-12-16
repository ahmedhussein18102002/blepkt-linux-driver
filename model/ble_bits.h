/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BLE_BITS_H
#define BLE_BITS_H
#ifdef __KERNEL__
#include <linux/types.h>
typedef u8 bp_u8;
typedef u32 bp_u32;
#else
#include <stdint.h>
typedef uint8_t bp_u8;
typedef uint32_t bp_u32;
#endif
#define BP_MAX_PDU 257u
#define BP_MAX_FRAME 260u
#define BP_ENCODE 0u
#define BP_DECODE 1u
#define BP_OK 0u
#define BP_BAD_CONFIG 1u
#define BP_BAD_CRC 2u

bp_u32 bp_crc(const bp_u8 *p, bp_u32 n, bp_u32 init);
void bp_crc_bytes(bp_u32 crc, bp_u8 *out);
void bp_whiten(bp_u8 *p, bp_u32 n, bp_u32 channel);
/* Input and output must be different 260-byte buffers. */
bp_u32 bp_process(bp_u32 mode, bp_u32 channel, bp_u32 init,
		  const bp_u8 *in, bp_u32 n, bp_u8 *out,
		  bp_u32 *outlen, bp_u32 *crc);
#endif
