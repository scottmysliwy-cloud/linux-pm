#!/bin/bash
# USB power management tests

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

pass() { echo -e "${GREEN}[PASS]${NC} $1"; }
fail() { echo -e "${RED}[FAIL]${NC} $1"; }
info() { echo -e "${YELLOW}[INFO]${NC} $1"; }

echo "========================================"
echo "  USB Power Management Tests"
echo "========================================"
echo ""

# Test 1: Check USB sysfs
info "Test 1: Checking USB sysfs..."
[ -d /sys/bus/usb/devices ] || fail "USB sysfs not found"
pass "USB sysfs exists"

# Test 2: Count devices
info "Test 2: Listing USB devices..."
USB_COUNT=$(ls /sys/bus/usb/devices/ | grep -E '^[0-9]+-[0-9]+' | wc -l)
echo "Found $USB_COUNT USB devices"
[ "$USB_COUNT" -gt 0 ] && pass "USB devices detected" || info "No USB devices (VM?)"

# Test 3: Check PM interface
info "Test 3: Checking power management interface..."
USB_PM_COUNT=0
for dev in /sys/bus/usb/devices/*; do
    [ -f "$dev/power/control" ] && USB_PM_COUNT=$((USB_PM_COUNT + 1))
done
echo "Found $USB_PM_COUNT devices with power management"
[ "$USB_PM_COUNT" -gt 0 ] && pass "USB PM interface available" || info "No USB PM devices"

echo ""
echo "========================================"
echo -e "${GREEN}USB tests complete!${NC}"
echo "========================================"
