KDIR ?= /lib/modules/$(shell uname -r)/build
.PHONY: hello
hello:
	$(MAKE) -C $(KDIR) M=$(CURDIR)/hello W=1 modules

CC ?= cc
CFLAGS ?= -O2 -g -Wall -Wextra -Werror
.PHONY: test-model
build:
	mkdir -p build
build/libble.so: model/ble_bits.c model/ble_bits.h | build
	$(CC) $(CFLAGS) -std=c11 -shared -fPIC -o $@ model/ble_bits.c
test-model: build/libble.so
	python3 tests/test_model.py
.PHONY: test-regs test
build/test-regs: tests/test_regs.c model/ble_bits.c model/reg_model.c model/reg_model.h include/blepkt_regs.h model/ble_bits.h | build
	$(CC) $(CFLAGS) -std=c11 -Imodel -Iinclude -o $@ tests/test_regs.c model/ble_bits.c model/reg_model.c
test-regs: build/test-regs
	./build/test-regs
test: test-model test-regs
.PHONY: modules
modules: hello
	$(MAKE) -C $(KDIR) M=$(CURDIR)/driver W=1 modules
.PHONY: userspace
USER_CC ?= $(CC)
USER_LDFLAGS ?=
build/blepktctl: tools/blepktctl.c include/blepkt_uapi.h | build
	$(USER_CC) $(CFLAGS) -Iinclude -o $@ tools/blepktctl.c $(USER_LDFLAGS)
build/test-driver: tests/test_driver.c include/blepkt_uapi.h model/ble_bits.c model/ble_bits.h | build
	$(USER_CC) $(CFLAGS) -Iinclude -Imodel -o $@ tests/test_driver.c model/ble_bits.c $(USER_LDFLAGS)
userspace: build/blepktctl build/test-driver
.PHONY: test-rtl rtl-vectors
test-rtl:
	python3 tests/test_rtl.py
rtl-vectors:
	python3 tests/test_rtl.py --generate-only
.PHONY: test-axi
test-axi: | build
	iverilog -g2012 -Wall -s tb_axi -o build/tb_axi rtl/blepkt_core.v rtl/blepkt_axi_lite.v tests/tb_axi.sv
	vvp build/tb_axi
.PHONY: test-installer check-host
test-installer:
	python3 tests/test_installer.py
check-host: test userspace rtl-vectors test-installer
	bash -n vm/run_qemu.sh
	python3 -m py_compile model/ble_model.py tests/test_model.py tests/test_rtl.py qemu/install.py qemu/test_qtest.py
.PHONY: test-initramfs
test-initramfs:
	python3 tests/test_initramfs.py
check-host: test-initramfs
