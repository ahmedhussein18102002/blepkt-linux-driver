# Phase 4 — platform bus, device discovery and misc device

A platform device describes a non-discoverable peripheral. When its
compatible string matches our OF table (or the synthetic device's name),
the driver core invokes probe. The device tree is data, not executable code.
The kernel translates reg and interrupts into resources. In probe use
platform_get_resource and devm_ioremap_resource to reserve and map the physical
range into a virtual __iomem address. An ID check protects against binding
to wrong hardware; it is not a guarantee of valid board wiring.

In simulated mode module_init registers a synthetic platform_device. The
same probe creates a misc device, assigning a dynamic minor and an instance
number via IDA. devtmpfs/udev creates /dev/blepkt0; default mode 0600 makes it
root-only for the lab. No mknod or hardcoded major. In real mode the module
does NOT manufacture a device; the DT does.

Read driver/main.c in this order: init -> driver -> probe -> open -> release
-> remove -> exit. Probe publishes the node only when resources ready.
misc core sets private_data to miscdevice; open uses container_of to find
the enclosing device and takes a reference. An fd can outlive an unbind, so
device memory is kref-owned, not devm-allocated. A mutex protects dead state
and operations. Remove deregisters first (no new opens), drains transactions,
sets dead, tears down hardware, then drops the owner reference. The open file
pins the module via fops.owner. Devm releases mapping only after remove;
existing fds later return ENODEV rather than dereferencing a dead mapping.

Run in Linux 6.12 VM:
```sh
make modules KDIR=/lib/modules/$(uname -r)/build
sudo insmod driver/blepkt.ko sim=1
ls -l /dev/blepkt0
sudo sh -c 'exec 3<>/dev/blepkt0; exec 3>&-'
sudo rmmod blepkt
```
Check dmesg. At this phase the device is only openable; next commit adds I/O.
Exercise: trace the ID check failure and misc_register failure. Why do we not
free devm resources manually? What if rmmod is attempted with an fd open?

References:
https://docs.kernel.org/driver-api/misc_devices.html
https://docs.kernel.org/driver-api/driver-model/platform.html
