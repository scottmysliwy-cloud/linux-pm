# Root Makefile for Linux Power Management

PREFIX ?= /usr
SYSCONFDIR ?= /etc
SYSTEMD_UNIT_DIR ?= $(PREFIX)/lib/systemd/system

all: kernel daemon cli

kernel:
	$(MAKE) -C kernel

daemon:
	$(MAKE) -C daemon

cli:
	$(MAKE) -C cli

clean:
	$(MAKE) -C kernel clean
	$(MAKE) -C daemon clean
	$(MAKE) -C cli clean

install: all
	@echo "Installing kernel module..."
	$(MAKE) -C kernel install
	@echo "Installing daemon..."
	$(MAKE) -C daemon install
	@echo "Installing CLI..."
	$(MAKE) -C cli install
	@echo "Installing configuration..."
	install -D -m 644 config/power-mgmt.conf.example $(DESTDIR)$(SYSCONFDIR)/power-mgmt/power-mgmt.conf.example
	install -D -m 644 config/power-mgmt.service $(DESTDIR)$(SYSTEMD_UNIT_DIR)/power-mgmt.service
	@echo ""
	@echo "Installation complete!"
	@echo ""
	@echo "Next steps:"
	@echo "1. Copy config: cp $(SYSCONFDIR)/power-mgmt/power-mgmt.conf.example $(SYSCONFDIR)/power-mgmt/power-mgmt.conf"
	@echo "2. Edit config: nano $(SYSCONFDIR)/power-mgmt/power-mgmt.conf"
	@echo "3. Load kernel module: modprobe power_mgmt"
	@echo "4. Enable service: systemctl enable --now power-mgmt"

uninstall:
	$(MAKE) -C kernel unload || true
	$(MAKE) -C daemon uninstall
	$(MAKE) -C cli uninstall
	rm -rf $(DESTDIR)$(SYSCONFDIR)/power-mgmt
	rm -f $(DESTDIR)$(SYSTEMD_UNIT_DIR)/power-mgmt.service

.PHONY: all kernel daemon cli clean install uninstall
