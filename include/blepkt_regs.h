/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef BLEPKT_REGS_H
#define BLEPKT_REGS_H
#define BP_ID         0x000u
#define BP_CONTROL    0x004u
#define BP_STATUS     0x008u
#define BP_MODE       0x00cu
#define BP_CHANNEL    0x010u
#define BP_SEED       0x014u
#define BP_LEN        0x018u
#define BP_IRQ_ENABLE 0x01cu
#define BP_IRQ_STATUS 0x020u
#define BP_OUT_LEN    0x024u
#define BP_CRC        0x028u
#define BP_ERROR      0x02cu
#define BP_INPUT      0x100u
#define BP_OUTPUT     0x300u
#define BP_SIZE       0x1000u
#define BP_ID_VALUE   0x42500101u
#define BP_START      1u
#define BP_RESET      2u
#define BP_BUSY       1u
#define BP_DONE       2u
#define BP_ERR        4u
#define BP_IRQ        1u
#endif
