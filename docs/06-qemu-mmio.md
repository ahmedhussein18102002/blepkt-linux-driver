# Phase 7 — QEMU device and ARM device tree

Sim=1 only exercises Linux software scheduling; it never uses ioremap or a
GIC. QEMU models a peripheral behind an actual guest physical address. The
guest writel produces a virtual bus transaction; QEMU MemoryRegionOps calls
the host-side register model. START schedules a virtual timer. At expiry
the C model publishes status/result and drives qemu_irq into the emulated GIC.
The guest interrupt controller dispatches the kernel IRQ; guest ISR W1C
deasserts the line. The driver is unchanged, sim=0.

Target: local QEMU v9.2.0 ARM virt extension. Installer adds a SysBus QOM device
to hw/arm, compiled with CONFIG_ARM_VIRT; inserts mapping after GIC creation
before virtio creation in hw/arm/virt.c. Review that exact version's memmap and
IRQ map: proposed lab allocation 0x0b000000–0x0b000fff, SPI 15 (virtio begins at
SPI 16). Do not assume these assignments are safe for another version or
machine. DT reg uses two address and two size cells, interrupt cells encode
SPI type 0, SPI index 15 (GIC hardware INTID 47), level-high flag 4. Linux
assigns its own virtual IRQ number. The example DTS is illustrative, not a boot
DT; QEMU adds a node to its generated DT itself.

```sh
# On a development machine with network access:
git clone --branch v9.2.0 --depth 1 https://gitlab.com/qemu-project/qemu.git /tmp/qemu-lab
python3 qemu/install.py /tmp/qemu-lab
git -C /tmp/qemu-lab diff
mkdir /tmp/qemu-lab/build
cd /tmp/qemu-lab/build
../configure --target-list=aarch64-softmmu --disable-werror
ninja
# return to this lab
timeout 30 python3 qemu/test_qtest.py /tmp/qemu-lab/build/qemu-system-aarch64
QEMU=/tmp/qemu-lab/build/qemu-system-aarch64 SIM=0 KDIR=/path/linux-build BUSYBOX=/path/busybox vm/run_qemu.sh
```
Install QEMU's documented build dependencies (glib2, pixman, ninja, Python
venv, etc.). The installer refuses dirty or different-tag trees and checks
insertion anchors. This is a local change to virt, not an upstream-ready
machine type or migration-compatible model. It shares the C algorithm, so
QEMU versus sim agreement doesn't independently prove the bit algorithm.
Qtest tests bus values and timer/ack; the guest tests additionally prove
platform discovery and interrupt delivery. Check /proc/interrupts on a manual
boot, /sys/bus/platform/devices, and the DT from -machine virt,dumpdtb=...
Use dtc -I dtb -O dts to inspect. Failure diagnosis: no node => DT/match;
ID mismatch => address or endianness; timeout => wrong GIC wiring/ack or reset.
QEMU device has not been built in the supplied environment; exact integration
and version API compatibility require the stated build/test gate.

Reference: https://www.qemu.org/docs/master/system/arm/virt.html
Pinned source: https://gitlab.com/qemu-project/qemu/-/tree/v9.2.0/hw/arm
