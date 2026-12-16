# Phase 8 — FPGA SoC integration (Zynq-7000 / ZedBoard target)

The PS contains Cortex-A9 CPUs, DDR controller, GIC and AXI master. The PL
contains programmable LUTs/flip-flops/RAM implementing our RTL. Linux executes
on the PS; the RTL cannot call C functions or allocate kernel memory.
PS M_AXI_GP0 -> AXI interconnect/protocol conversion -> S_AXI-Lite -> register
core; FCLK0 clocks all; reset IP synchronizes active-low reset; level IRQ
from core -> PS IRQ_F2P[0] -> GIC -> driver.

AXI-Lite uses independent channels AW (address), W (data/strobes), B (write
response), AR (read address), R (read response). VALID and READY together on
a clock edge transfer information. Master can send W before AW or vice versa;
wrapper holds both independently then writes once. BVALID/BRESP and RVALID/
RDATA/RRESP are held until READY. Only one outstanding read/write (adequate for
control). Partial writes or unaligned requests get SLVERR, no register
side effect. Read in same cycle as commit sees old register value. Core reset
control does not reset bus handshakes. No DMA/clock-domain crossing.

## Build and test
1. On a workstation, install Vivado supporting xc7z020 and ZedBoard board
   definition. Before building a bitstream run make test-rtl and make test-axi.
   AXI testbench separates AW and W, stalls response channels, checks single
   write, partial strobe/unaligned rejection, IRQ, reset and known frame.
2. Use provided fpga/zedboard.tcl starter (version/board-specific, not yet run).
   In Tcl console `get_board_parts *zed*`, select correct exact board part:
   ```sh
   BOARD_PART=your-installed-zedboard-part vivado -mode batch -source fpga/zedboard.tcl
   ```
   If module-ref interface or address inference differs, manually build the
   same BD: PS7 board preset, enable GP0 master/FCLK0/PL IRQ, add RTL module
   reference or package IP with S_AXI 32-bit, 4KiB, connect interconnect,
   proc_sys_reset, and single interrupt (DIRECT ordering). Set Address Editor
   base 0x43c00000, range 4K. Verify all clocks/reset polarity in Validate Design.
   If interrupt pin is wider than one, use xlconcat with zeros in upper bits.
   Do not program an arbitrary board with ZedBoard's DDR/pin constraints.
3. Review timing report: WNS must be >=0 and no unconstrained paths; review
   resources. Export XSA/bitstream and use your board's supported PetaLinux/
   Yocto or U-Boot flow to boot Linux 6.12 configured for Zynq. Load the correct
   bitstream and enable FCLK before publishing DT node (see fpga/blepkt-zynq.dtsi).
   The node assumes 1-cell address/size on &amba; verify actual board tree.
   UG585 and PG082 direct ordering: IRQ_F2P[0] -> INTID 61 -> SPI cell 29.
   Do not bind if bitstream/clock/reset isn't ready; accesses may hang the bus.
4. Cross build:
   ```sh
   make modules ARCH=arm CROSS_COMPILE=arm-linux-gnueabihf- KDIR=/path/zynq-kernel-build
   arm-linux-gnueabihf-gcc -static -Wall -Wextra -Werror -Iinclude -Imodel tests/test_driver.c model/ble_bits.c -o test-driver-arm
   ```
   Transfer module and test-driver to board, then insmod blepkt.ko sim=0;
   run ./test-driver-arm /dev/blepkt0 (no sim argument), check dmesg,
   /proc/interrupts before/after, and compare results against oracle.
   Re-run after unloading/reloading module; verify no stuck IRQ.
5. Use ILA probes for AW/W handshakes, register writes, BUSY/DONE and irq.
   Measure end-to-end ioctl latency separately from core cycles; don't claim
   throughput based on simulation alone. No physical board measurements exist
   yet. The acceptance gate is a clean bitstream build and the same driver
   tests on hardware.

References:
https://docs.amd.com/r/en-US/ug585-zynq-7000-SoC-TRM/Interrupt-Signals
https://docs.amd.com/r/en-US/ug585-zynq-7000-SoC-TRM/Shared-Peripheral-Interrupts-SPI
