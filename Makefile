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

test: all
	@echo "========================================"
	@echo "  Running Test Suite"
	@echo "========================================"
	@echo ""
	@if [ -d tests ]; then \
		cd tests && chmod +x *.sh 2>/dev/null || true; \
		echo "Running compilation tests..."; \
		./test-compile.sh || exit 1; \
		echo ""; \
		echo "Running USB tests..."; \
		./test-usb.sh || exit 1; \
		echo ""; \
		echo "Running battery tests..."; \
		./test-battery.sh || exit 1; \
		echo ""; \
		echo "========================================"; \
		echo "All tests passed!"; \
		echo "========================================"; \
	else \
		echo "Error: tests/ directory not found"; \
		exit 1; \
	fi

test-quick: all
	@echo "Running quick compilation test..."
	@if [ -d tests ] && [ -f tests/test-compile.sh ]; then \
		cd tests && chmod +x test-compile.sh && ./test-compile.sh; \
	else \
		echo "Error: test-compile.sh not found"; \
		exit 1; \
	fi

.PHONY: all kernel daemon cli clean install uninstall test test-quick
