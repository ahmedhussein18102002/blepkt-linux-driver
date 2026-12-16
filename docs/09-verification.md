# Verification record and remaining gates (2026-12-16)

Executed in the provided workspace (x86_64 Linux, GCC and Python).
Actual console output: [evidence/host-tests.txt](../evidence/host-tests.txt).

| Item | Status | Evidence |
|---|---|---|
| Python oracle and C CRC/whitening | PASS | 3 unittest groups; 360 channel-length combinations with encode, decode and corrupt-frame checks and invalid input; independent Bluetooth vector |
| MMIO behavioral register model | PASS | compiled C assertions: status, IRQ mask/W1C, busy rejection, round trip, config error, reset |
| Reg model ASan/UBSan | PASS with leak checking disabled | host LeakSanitizer cannot run in tracing environment; register test uses no heap allocations |
| CLI and driver test userspace source | BUILD PASS | gcc -Wall -Wextra -Werror; not invoked against device |
| QEMU patch installer & initramfs builder | PASS (unit test) | fixture checks guards and files; newc parser checks executable, links and /dev/console device |
| RTL expected-vector generation | PASS | 728 generated transactions, including last CRC byte flips |
| Kernel module build / load | NOT RUN | no kernel build headers or guest module loader available |
| Guest sim=1 tests | NOT RUN | no QEMU, guest kernel image or ARM cross-toolchain |
| RTL simulation / synthesis | NOT RUN | Icarus/Verilator unavailable; vector generation is not simulation |
| QEMU device build, DT and qtest | NOT RUN | QEMU source/toolchain unavailable; fixture is not QEMU |
| AXI simulation and Vivado / physical FPGA | NOT RUN | no RTL simulator, Vivado, board, or silicon |

Use the eight phase guides to run each remaining gate. The initial user plan
excluded 7 and 8; this repository includes source, integration recipes and
verification tests for them, not validated implementations on hardware.
Original decisions: an educational BLE digital primitive, exclusive single
job MMIO ABI, word-aligned PIO not DMA, private misc device, Linux 6.12,
QEMU 9.2.0, ZedBoard/Zynq-7000 as example target, GPL-compatible code.
Commercial IP availability is unknown. The original delivery was a local Git bundle. This GitHub repository
recreates the same phase history for convenient review. These choices can
be changed by you.

Evidence is intentionally conservative: C host simulation cannot establish
IRQ latency, AXI timing, board address wiring or that a kernel module builds.
Before representing as an end-to-end project execute all marked gates.
