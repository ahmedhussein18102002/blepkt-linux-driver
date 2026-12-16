KDIR ?= /lib/modules/$(shell uname -r)/build
.PHONY: hello
hello:
	$(MAKE) -C $(KDIR) M=$(CURDIR)/hello W=1 modules
