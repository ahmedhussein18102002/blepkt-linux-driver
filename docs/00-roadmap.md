# Phase 1 — environment and first module

## What you are building
An IP core is a reusable digital circuit (or analog/mixed-signal block).
A silicon vendor delivers RTL/netlist, a register spec, timing/reset/clock
requirements and verification collateral. An SoC integrator connects the IP
to a CPU bus and interrupt controller. A kernel engineer makes that hardware
safe to share and exposes a stable API to applications.

Here the hypothetical IP is digital baseband bit processing. Unlike a PLL or
SerDes, its behavior can be checked using bytes, no lab equipment. It is an
original learning design; we cannot establish that an equivalent commercial
IP has no existing upstream driver.

## Prepare a safe VM
Use Debian/Ubuntu in a VM with a snapshot (not your workstation's kernel).
Install build-essential, git, python3, matching linux-headers, kmod, iverilog,
device-tree-compiler; for ARM later install gcc-aarch64-linux-gnu, QEMU build
dependencies and a cross-compiled Linux kernel. Use kernel 6.12 for this lab.
Guest kernel must enable modules, devtmpfs and OF for real MMIO.
```sh
uname -r
make hello
modinfo hello/hello.ko
sudo insmod hello/hello.ko
sudo dmesg | tail
sudo rmmod hello
sudo dmesg | tail
```
Kbuild creates a relocatable ELF .ko; the module loader resolves exported
symbols, calls module_init, and tracks references. Unlike a userspace crash,
a kernel bug can hang the entire OS. module_exit releases resources in reverse
order; a nonzero init return rejects loading. GPL license metadata enables
GPL-only kernel exports and avoids proprietary-module taint.

Gate: observe both hello and goodbye in dmesg, no WARN/Oops. Do not claim
the gate passed until run on a real guest with matching headers.
Exercise: return -EINVAL from init; explain why exit is not called.

## Plan checkpoints
1. Hello module. 2. Python oracle + C. 3. MMIO contract/model.
4. Platform probe and misc character device. 5. ioctl + interrupt/recovery.
6. Synthesizable Verilog + simulation. 7. QEMU ARM model plus generated DT.
8. AXI-Lite wrapper and Zynq integration. At each commit read its corresponding
guide, predict behavior, run tests, and make one change yourself.
