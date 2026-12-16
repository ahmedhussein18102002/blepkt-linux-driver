# Read, run, break, fix: study and interview guide

## Map the same concepts across levels
| Concept | Python/C | RTL | Kernel |
|---|---|---|---|
| CRC register | integer or bit list | 24 flops, XOR feedback | only reads CRC result |
| Whitening state | seven-bit LFSR | 7 flops + XOR gates | configures channel |
| Packet memory | arrays | 260-byte RAM arrays | packs little-endian words |
| Busy/terminal state | bp_regs_write/finish | VALIDATE/PAYLOAD/TRAILER | mutex + status check |
| IRQ | pending AND enable | signal into interrupt controller | acknowledge and complete |
| Abort | reset plus cancellation | reset FSM/pending | cancel work or reset + synchronize_irq |

## Worked request
TX 00 03 42 4c 45 on channel 37 with seed 0x555555. The client puts five
bytes into a 552-byte ABI struct and invokes BLEPKT_IOC_RUN. On entry,
copy_from_user returns count not copied (not negative errno); driver checks
it. It serializes ownership, resets previous activity and writes
MODE=0, CHANNEL=37, SEED=0x555555, LEN=5. INPUT word 0x4c420300 at offset
0x100, second 0x00000045 at 0x104. Enable and START.

Algorithm iterates 40 PDU bits, producing 0x945073. Reverse bit order within
each CRC byte for wire bytes 29 0a ce, append to PDU. First whitening
mask bytes are 8d d2, so first output bytes 8d d1. Final frame
8d d1 15 ed 78 8e 6c 7e. Hardware raises pending, ISR clears pending but
DONE remains. OUT_LEN=8, CRC=0x945073, OUTPUT words 0xed15d18d,
0x7e6c8e78. Linux extracts bytes, resets hardware, releases mutex and copies
back. RX reverses whitening and CRC verifies. Flip a bit in first frame byte
then RX: mismatch => output length 0, error 2 (not errno).

## Debugging drills (perform each on a branch)
1. Change CRC polynomial from 0x65b. Run make test-model; compare bit traces
   with Python. Identify that changing bit order can yield equally plausible
   but wrong CRC values. The checked Bluetooth sample forced the state
   representation to be distinguished from the transmitted bytes; the test
   uses 945073 versus 290ace, not a little-endian integer cast.
2. Change BP_IRQ_STATUS W1C to assignment. Test-regs catches ack semantics.
   Why does an uncleared level IRQ storm? Why must ACK preserve DONE?
3. Skip cancel_delayed_work_sync in quiesce. Simulated timeout then new job
   can overlap old work. Explain stale completion and lifetime race; revert
   before running in a VM. Don't run unsafe modifications on a host.
4. Remove mutex from ioctl. Two independent file descriptors can interleave
   config/buffer writes. The test_driver concurrent client portion exercises
   this race; not guaranteed to fail every run; add stress/hardware traces.
5. In RTL, use only mismatch latch when checking last CRC byte. Nonblocking
   semantics make final-byte-only corruption potentially pass. Extend bench
   with last-byte flips and compare to oracle.
6. In AXI wrapper, assume AWVALID and WVALID arrive together. Testbench
   intentionally separates them; this is a common bus bring-up failure.
7. In QEMU, disconnect IRQ or change DT IRQ index; guest probe might work but
   ioctl times out. Use qtest for bus/timer and /proc/interrupts for routing.
8. On hardware, compare expected transfer with ILA trace. Check FCLK/reset
   and address segmentation before loading driver, not by blind /dev/mem
   probing. Read status and irq at the logic level.

## Questions to be able to defend at an interview
- How is a physical MMIO address different from a virtual mapping? Why
  readl/writel vs volatile? What is posted write flush?
- How do DT compatible and reg become platform device? Why didn't real
  hardware require device registration in module_init?
- Can two IRQs arrive before wait? Why initialize completion before START?
  Can a mutex be acquired in hard IRQ? What is a spinlock?
- Why separate error result from errno? How would you evolve ioctl ABI?
- Why do we keep state until last open FD closes on unbind? When does devm
  release resources? Why is free_irq ordered before last reference?
- How do RTL nonblocking assignments differ from sequential C? What is
  the throughput vs latency tradeoff in bit-serial, byte-parallel, and
  wide parallel CRC implementation? Does FPGA timing match simulation?
- How can DMA improve PIO? Discuss physical vs DMA addresses, coherent vs
  streaming buffers, cache synchronization, descriptor ownership, stop/reset.

## Learning journal template
For each milestone: state your prediction, draw the state machine or timing,
run the specified test and paste exact output plus tool/version, record a
failure and root cause, explain the fix, run the test again, and commit your
own change. Do not use simulated results as hardware claims. A compelling
CV line after hardware proof: "Implemented a custom BLE CRC/whitening
accelerator, Linux platform driver with interrupt-driven ioctl, QEMU MMIO
device, and AXI-Lite FPGA integration; verified with reference and hardware
tests." Until then say which tests are host-only.

## Next steps toward production
A proper vendor hardware datasheet should include reset/clock/power sequence,
address and IRQ resources, timeout guarantees, concurrency rules, silicon
revision and errata. Add signed-off DT YAML binding and dt_binding_check,
checkpatch and sparse, KASAN + lockdep run in test VM, CI cross builds,
runtime PM, and a throughput benchmark. Add DMA only after learning coherent
memory and ordering; add IOMMU and threat model before exposing to untrusted
applications. CRC/whitening are not security controls.
