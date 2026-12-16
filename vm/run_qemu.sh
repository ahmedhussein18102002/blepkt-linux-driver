#!/usr/bin/env bash
# Build an initramfs from a matching ARM64 kernel build and a STATIC ARM64 BusyBox.
set -euo pipefail
cd "$(dirname "$0")/.."
: "${KDIR:?set KDIR to built ARM64 Linux 6.12 tree}"
: "${BUSYBOX:?set BUSYBOX to a static ARM64 BusyBox}"
KDIR=$(realpath "$KDIR")
BUSYBOX=$(realpath "$BUSYBOX")
CROSS_COMPILE=${CROSS_COMPILE:-aarch64-linux-gnu-}
QEMU=${QEMU:-qemu-system-aarch64}
SIM=${SIM:-1}
[[ "$SIM" == 0 || "$SIM" == 1 ]]
IMAGE=${IMAGE:-$KDIR/arch/arm64/boot/Image}
make modules KDIR="$KDIR" ARCH=arm64 CROSS_COMPILE="$CROSS_COMPILE"
mkdir -p build
"${CROSS_COMPILE}gcc" -Wall -Wextra -Werror -O2 -static -Iinclude tests/test_driver.c -o build/test-driver-arm64
"${CROSS_COMPILE}gcc" -Wall -Wextra -Werror -O2 -static -Iinclude tools/blepktctl.c -o build/blepktctl-arm64
root=$(mktemp -d)
trap 'rm -rf "$root"' EXIT
mkdir -p "$root"/{bin,proc,sys,dev}
cp "$BUSYBOX" "$root/bin/busybox"
for cmd in sh mount insmod rmmod ls dmesg poweroff; do ln -s busybox "$root/bin/$cmd"; done
cp hello/hello.ko driver/blepkt.ko build/test-driver-arm64 build/blepktctl-arm64 "$root/"
cat > "$root/init" <<'INIT'
#!/bin/sh
export PATH=/bin
fail() { echo "BLEPKT_VM_FAIL"; dmesg; poweroff -f; }
mount -t proc proc /proc || fail
mount -t sysfs sysfs /sys || fail
mount -t devtmpfs devtmpfs /dev || fail
insmod /hello.ko || fail
rmmod hello || fail
INIT
printf 'insmod /blepkt.ko sim=%s || fail\n' "$SIM" >> "$root/init"
cat >> "$root/init" <<INIT
/test-driver-arm64 /dev/blepkt0 $( [[ "$SIM" == 1 ]] && echo sim || true ) || fail
/blepktctl-arm64 /dev/blepkt0 tx 37 0x555555 0003424c45 || fail
rmmod blepkt || fail
echo BLEPKT_VM_PASS
poweroff -f
INIT
chmod +x "$root/init"
(cd "$root"; find . -print0 | cpio --null -o -H newc --quiet) | gzip -c > build/initramfs.cpio.gz
timeout 120 "$QEMU" -machine virt,gic-version=2 -cpu cortex-a57 -smp 2 -m 512M \
    -nographic -no-reboot -kernel "$IMAGE" -initrd build/initramfs.cpio.gz \
    -append "console=ttyAMA0 rdinit=/init panic=1" 2>&1 | tee build/qemu-sim"$SIM".log
grep -q BLEPKT_VM_PASS build/qemu-sim"$SIM".log
! grep -Eq 'BLEPKT_VM_FAIL|Kernel panic|WARNING:|Oops:' build/qemu-sim"$SIM".log
