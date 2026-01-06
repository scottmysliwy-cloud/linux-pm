#!/bin/bash
# Battery monitoring tests

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

pass() { echo -e "${GREEN}[PASS]${NC} $1"; }
info() { echo -e "${YELLOW}[INFO]${NC} $1"; }

echo "========================================"
echo "  Battery Monitoring Tests"
echo "========================================"
echo ""

info "Checking system battery status..."
if [ -d /sys/class/power_supply ]; then
    for psu in /sys/class/power_supply/*; do
        if [ -f "$psu/type" ]; then
            TYPE=$(cat "$psu/type")
            echo "  $(basename $psu): $TYPE"
            [ "$TYPE" = "Battery" ] && [ -f "$psu/capacity" ] && \
                echo "    Capacity: $(cat $psu/capacity)%"
            [ -f "$psu/online" ] && echo "    Online: $(cat $psu/online)"
        fi
    done
    pass "Battery sysfs interface accessible"
else
    info "No /sys/class/power_supply (desktop system?)"
fi

echo ""
echo "========================================"
echo -e "${GREEN}Battery tests complete!${NC}"
echo "========================================"
