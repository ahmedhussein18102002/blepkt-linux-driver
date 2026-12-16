/* SPDX-License-Identifier: GPL-2.0-or-later WITH Linux-syscall-note */
#ifndef BLEPKT_UAPI_H
#define BLEPKT_UAPI_H
#include <linux/types.h>
#include <linux/ioctl.h>

#define BLEPKT_MAX_FRAME 260
#define BLEPKT_TX 0u
#define BLEPKT_RX 1u
#define BLEPKT_OK 0u
#define BLEPKT_BAD_CRC 2u

/* No pointers, longs, enums, implicit gaps, or kernel addresses in ABI. */
struct blepkt_job {
	__u32 mode;
	__u32 channel;
	__u32 crc_init;
	__u32 input_len;
	__u32 output_len;
	__u32 crc;
	__u32 error;
	__u32 reserved;
	__u8 input[BLEPKT_MAX_FRAME];
	__u8 output[BLEPKT_MAX_FRAME];
};
#define BLEPKT_IOC_RUN _IOWR('B', 0x01, struct blepkt_job)
#endif
