#!/bin/bash
# Compilation test script

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m'

pass() { echo -e "${GREEN}[PASS]${NC} $1"; }
fail() { echo -e "${RED}[FAIL]${NC} $1"; exit 1; }
info() { echo -e "${YELLOW}[INFO]${NC} $1"; }

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"

echo "========================================"
echo "  Compilation Tests"
echo "========================================"
echo ""

# Test 1: Check binaries exist
info "Test 1: Checking if binaries are built..."
[ -f "$PROJECT_DIR/kernel/power_mgmt.ko" ] || fail "Kernel module not found"
pass "Kernel module exists"

[ -f "$PROJECT_DIR/daemon/power-mgmt-daemon" ] || fail "Daemon not found"
pass "Daemon binary exists"

[ -f "$PROJECT_DIR/cli/power-mgmt" ] || fail "CLI not found"
pass "CLI binary exists"

echo ""
echo "========================================"
echo -e "${GREEN}All compilation tests passed!${NC}"
echo "========================================"
