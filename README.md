# BLE packet engine IP laboratory

An original educational semiconductor IP + Embedded Linux driver project.
A small digital accelerator takes bytes from an SoC CPU, calculates Bluetooth
LE CRC-24 and data whitening, and interrupts Linux when finished. The receive
path dewhitens and validates the CRC. No radio hardware needed until the FPGA
step (even on FPGA it is a digital accelerator, not a Bluetooth radio).
This is not a Si-Vision commercial product, a claim that an equivalent IP
has never existed, a BlueZ HCI driver, or a production-certified controller.
It solves the same kind of integration problem, with our own documented ABI.

## Architecture
```
                 Linux guest / SoC
  application -> ioctl -> platform/misc driver -> IRQ handler
                                |                      ^
                     readl/writel                       |
                 (or in-kernel C simulation)            |
                                v                      |
                 +-------------------------------------+--+
                 | register bank | FSM | CRC | whitener   |
                 | 260-byte input and output buffers      |
                 +----------------------------------------+
                        QEMU SysBus OR AXI-Lite (FPGA)
```

Same UAPI, register contract, and driver across sim, QEMU MMIO and FPGA.
Only the software model is actually executed in this delivery environment.
The RTL is independently written; QEMU and kernel sim share the portable
register/bit model. Read [verification record](docs/09-verification.md)
before claiming hardware success.

## Begin here

Ubuntu/Debian/Linux VM with Python 3.9+ (randbytes), gcc and make:
```sh
make check-host
```
Then install Icarus Verilog and run `make test-rtl` and `make test-axi`.
For Linux 6.12 headers matching your VM:
```sh
make modules
make userspace
sudo insmod driver/blepkt.ko sim=1
sudo ./build/blepktctl /dev/blepkt0 tx 37 0x555555 0003424c45
sudo ./build/test-driver /dev/blepkt0 sim
sudo rmmod blepkt
```
Expected TX: crc=945073 error=0 output=8dd115ed788e6c7e.
Use a VM snapshot, not your everyday workstation. The CLI/test executable
needs the real character device; compiling is not executing.

## Study in Git order

Each phase has a separate commit; the final review commit strengthens tests
and packages the results. If this is the ZIP snapshot, clone the accompanying
bundle to see history: `git clone blepkt-ip.bundle blepkt-ip-history`.
From the cloned repo: `git log --oneline --reverse`, `git show <commit>`,
`git diff <phase1> <phase2>`; use `git switch --detach <commit>` to replay,
or create a branch to experiment. Return with `git switch main`.
Do not checkout a phase with a loaded module; unload first in a guest.

| Phase | Learn | Read | Evidence/gate |
|---|---|---|---|
| 1 | Kernel loader, Kbuild | [00-roadmap](docs/00-roadmap.md) | hello VM module load/unload (pending) |
| 2 | CRC/LFSR, bit order | [01-bit-engine](docs/01-bit-engine.md) | C/Python vectors PASS |
| 3 | MMIO, W1C, races | [02-registers](docs/02-registers.md) | C register tests PASS |
| 4 | Probe, resources, lifetime | [03-platform-driver](docs/03-platform-driver.md) | misc node (pending) |
| 5 | ioctl, mutex, interrupt, recovery | [04-ioctl-irq](docs/04-ioctl-irq.md) | guest tests pending; host build PASS |
| 6 | Clocked RTL, FSM, scoreboard | [05-rtl](docs/05-rtl.md) | generated 728 cases; RTL simulation pending |
| 7 | QEMU SysBus, MMIO, FDT/GIC | [06-qemu-mmio](docs/06-qemu-mmio.md) | installer fixture PASS; build + sim=0 pending |
| 8 | AXI4-Lite, FPGA, SoC | [07-fpga](docs/07-fpga.md) | AXI testbench and board bring-up pending |

Use [debugging and study exercises](docs/08-debugging-and-study.md) after
each phase. Original user-provided plan preserved in docs/original-plan.md.
No copy of third-party proprietary hardware/driver code or documentation.

## Layout
- model/: independent Python oracle, portable C algorithm, C register model
- include/: register offsets, fixed-width userspace ABI
- hello/, driver/: out-of-tree Linux kernel module sources, Kbuild
- tools/: userspace CLI; tests/: model, registers, Linux endpoint, RTL, AXI tests
- rtl/: synthesizable core and AXI-Lite slave
- qemu/: QOM/SysBus model, guarded installer for QEMU v9.2.0, qtest and DTS excerpt
- vm/: repeatable ARM guest initramfs/runner
- fpga/: ZedBoard Vivado starter and DT fragment
- docs/: architecture, why each design decision, test strategy, exercises

## Boundaries and next improvements
Linux 6.12 and QEMU 9.2.0 are intended baselines, not yet confirmed by builds.
The register map assumes powered, clocked hardware and synchronous abort.
No runtime PM, hot-unplug of physical bus, security boundary beyond a root-only
node, DMA, suspend/resume, production error-recovery, full BLE link layer, or
device-tree schema validation. A production driver would use the appropriate
Linux subsystem and vendor binding rather than a private misc ABI when
possible. The compatible string example,blepkt-v1 is lab-private and is not an
upstream vendor prefix. No claim of Bluetooth qualification, timing closure,
or FPGA test. See docs for how to reach those gates.

Original implementation code is offered under GPL-2.0-or-later except
hello.c (GPL-2.0) and UAPI with syscall note, as indicated in headers.
