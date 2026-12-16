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
