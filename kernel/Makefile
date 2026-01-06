# Makefile for power_mgmt kernel module

obj-m += power_mgmt.o
power_mgmt-objs := power_mgmt_main.o

# Kernel build directory
KDIR ?= /lib/modules/$(shell uname -r)/build

# Module installation directory
INSTALL_MOD_DIR ?= extra

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install: all
	$(MAKE) -C $(KDIR) M=$(PWD) INSTALL_MOD_DIR=$(INSTALL_MOD_DIR) modules_install
	depmod -a

load:
	insmod power_mgmt.ko

unload:
	rmmod power_mgmt

reload: unload load

.PHONY: all clean install load unload reload
