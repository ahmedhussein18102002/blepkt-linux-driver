# Phase 5 — ioctl, locking, IRQ and recovery
An ioctl is a synchronous request on an open file descriptor. _IOWR encodes
direction, magic, number and structure size. The shared UAPI uses __u32 fields
and fixed arrays, no pointers, and 552 bytes on 32/64-bit machines. A bad user
pointer yields EFAULT; unknown command ENOTTY; bad input EINVAL. A corrupt
received frame is a completed job (ioctl returns 0, error=2, length=0); system
failures use negative errno. ABI v1 reserved must be zero. No kernel address
or uninitialized output returned. Never dereference a user pointer in kernel.

## Execute a real request
```sh
make userspace
sudo ./build/blepktctl /dev/blepkt0 tx 37 0x555555 0003424c45
# expected crc=945073 error=0 output=8dd115ed788e6c7e
sudo ./build/blepktctl /dev/blepkt0 rx 37 0x555555 8dd115ed788e6c7e
sudo ./build/test-driver /dev/blepkt0 sim
```

Sequence (thread, registers, interrupt):
1. Copy/validate job once into kernel memory. Serialize one transaction using
   an interruptible mutex, which can sleep. Hardware is one-job deep.
2. Mask/reset, drain work/IRQ, initialize completion before START. This prevents
   an instant completion or stale IRQ from satisfying the next job.
3. Write configuration and pack bytes into 32-bit MMIO words; enable IRQ and
   START, read ID to flush. No busy-waiting.
4. The simulated backend schedules delayed work; inside a spinlock it updates
   its register state. It invokes the same ISR helper after releasing spinlock.
   On real hardware the GIC routes the level-high IRQ to the kernel ISR.
5. ISR reads pending, writes W1C, flushes, signals completion. An ISR must not
   sleep or take the transaction mutex. CPU resumes process context after IRQ.
6. Wait interruptibly with a 500 ms deadline. Check positive/zero/negative
   separately. Read terminal status and validate output_len against the job
   (including faulty hardware). Copy output only after unlock.
7. On every path after START, quiesce: cancel delayed work synchronously or
   reset/flush and synchronize_irq. RESET in this design is an abort contract.
   Mere timeout is insufficient; without cancellation old completion could
   finish a later request. If real hardware failed reset this would require
   more sophisticated offline/recovery policy.

Locking: mutex serializes requests/removal; spinlock only protects the
software model across work/read/write; completion communicates event without
taking the mutex. Removal first deregisters, then takes mutex, waits at most
one bounded transaction, resets, frees IRQ explicitly before dropping refs.
No devm IRQ lifetime mismatch. Do not use MAP_SHARED between processes for
control registers—this bypasses ownership.

## Test in ARM VM
Build Linux 6.12 arm64 defconfig with CONFIG_MODULES=y, CONFIG_DEVTMPFS=y,
CONFIG_BLK_DEV_INITRD=y, CONFIG_RD_GZIP=y and module signing policy allowing lab
modules; build Image and modules_prepare (full build for CONFIG_MODVERSIONS).
Provide matching static arm64 BusyBox. The Python newc builder adds /dev/console and /dev/null entries without root. Example:
```sh
KDIR=/path/linux-build BUSYBOX=/path/busybox-arm64 SIM=1 vm/run_qemu.sh
```
The script builds for the matching kernel, creates a small initramfs, uses
stock virt QEMU, runs hello and driver tests and looks for BLEPKT_VM_PASS.
Test-driver checks corruption, invalid inputs, bad address, unknown command,
two independent clients, 560 boundary encode/decode transactions, simulated timeout, signal, recovery, and unbind/rebind with a live fd. The signal
test uses a delayed child signal; under heavily overloaded guests it may need
timing adjustment. To explore unbind, hold an fd open, unbind via sysfs and
verify a valid ioctl returns ENODEV; close fd then rebind. Do not use forced
module removal.

References: https://docs.kernel.org/6.12/scheduler/completion.html
and https://docs.kernel.org/driver-api/ioctl.html
