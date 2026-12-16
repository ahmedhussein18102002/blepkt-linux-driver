# Phase 3 — hardware/software contract v1
4 KiB MMIO aperture, aligned little-endian 32-bit words; no byte transactions.
Physical base and interrupt are platform resources, not constants in driver.
Reserved/unmapped reads return zero, writes ignored. Numeric values are full
32-bit unless stated. Registers:

| Offset | Name | Access | Reset | Meaning |
|---|---|---|---|---|
| 000 | ID | RO | 42500101 | Magic + major/minor revision |
| 004 | CONTROL | WO | 0 | bit0 START, bit1 RESET (wins); self-clearing |
| 008 | STATUS | RO | 0 | bit0 BUSY, bit1 DONE, bit2 ERR |
| 00c | MODE | RW | 0 | 0 TX, 1 RX |
| 010 | CHANNEL | RW | 0 | valid 0–39 |
| 014 | SEED | RW | 555555 | valid 24-bit CRC init |
| 018 | LEN | RW | 0 | input byte count TX 0–257; RX 3–260 |
| 01c | IRQ_ENABLE | RW | 0 | bit0 enables terminal interrupt |
| 020 | IRQ_STATUS | W1C/RO | 0 | bit0 latched terminal event |
| 024 | OUT_LEN | RO | 0 | valid result bytes, zero on failure |
| 028 | CRC | RO | 0 | numeric 24-bit computed CRC |
| 02c | ERROR | RO | 0 | 0 success, 1 invalid config, 2 bad CRC |
| 100–200 | INPUT | WO | undefined | 65 words, 260 input byte slots |
| 300–400 | OUTPUT | RO | 0 visible | 65 words, valid only on DONE/no ERR |

The byte with smallest address is word bits [7:0]. E.g. four bytes 00 03 42 4c
are written as 0x4c420300, NOT 0x0003424c. Write all used bytes each transaction
and pad the last word with zero. Output padding and output while busy/error/
reset always read zero. Internal scratch RAM need not reset.

ID lets probe reject mismatched hardware. Configuration remains writable only
when idle. START from idle or DONE clears old result/status/pending, sets BUSY;
START and configuration/input writes while BUSY are ignored. Terminal
completion atomically clears BUSY, publishes CRC/error/result and sets DONE
and pending; DONE stays until new START or RESET. Invalid config completes with
error and no output; RX CRC mismatch similarly with computed CRC retained.
Level-high IRQ = IRQ_ENABLE[0] & IRQ_STATUS[0]. W1C acknowledges pending while
preserving DONE. Masking does not clear pending. If acknowledge coincides with
completion, completion wins. RESET aborts the job, masks and clears IRQ and
invalidates output; after the RESET write is observed, no old job may complete.
No descriptor queue, DMA, clocks controlled by driver, or multi-client hardware
ownership; software serializes use.

Protocol: reset -> program -> enable IRQ -> START -> wait -> read STATUS/ERROR/
CRC/OUT_LEN/output -> acknowledge. Driver ISR acknowledges before waking waiter.
Use readl/writel (not pointers or normal memcpy). A read of ID drains posted
writes on platforms that support this convention. See Linux I/O ordering:
https://docs.kernel.org/6.12/driver-api/io_ordering.html

Run make test-regs; read model/reg_model.c as an executable specification.
It is transaction-level, not timing-accurate. Exercise: explain why clearing
DONE on IRQ ACK would race the waiting thread, and why a stale IRQ after timeout
must be drained before reinitializing completion.
