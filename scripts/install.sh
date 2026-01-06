#!/bin/bash
# Installation script for Linux Power Management

set -e

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "Error: This script must be run as root"
    exit 1
fi

echo "Installing Linux Power Management System..."
echo ""

# Check dependencies first
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
if [ -f "$SCRIPT_DIR/check-deps.sh" ]; then
    echo "Checking dependencies..."
    bash "$SCRIPT_DIR/check-deps.sh" || {
        echo ""
        echo "Error: Dependency check failed."
        echo "Please install missing dependencies and try again."
        exit 1
    }
    echo ""
fi

# Build all components
echo "Building components..."
make clean
make

# Install
echo ""
echo "Installing components..."
make install

# Create config directory
echo ""
echo "Setting up configuration..."
mkdir -p /etc/power-mgmt

# Copy example config if config doesn't exist
if [ ! -f /etc/power-mgmt/power-mgmt.conf ]; then
    cp /etc/power-mgmt/power-mgmt.conf.example /etc/power-mgmt/power-mgmt.conf
    echo "Created default configuration at /etc/power-mgmt/power-mgmt.conf"
else
    echo "Configuration already exists at /etc/power-mgmt/power-mgmt.conf"
fi

# Load kernel module
echo ""
echo "Loading kernel module..."
if ! lsmod | grep -q power_mgmt; then
    modprobe power_mgmt || echo "Warning: Failed to load kernel module"
else
    echo "Kernel module already loaded"
fi

# Enable systemd service
echo ""
echo "Enabling systemd service..."
systemctl daemon-reload
systemctl enable power-mgmt.service

echo ""
echo "Installation complete!"
echo ""
echo "To start the service:"
echo "  systemctl start power-mgmt"
echo ""
echo "To check status:"
echo "  power-mgmt status"
echo ""
echo "To view logs:"
echo "  journalctl -u power-mgmt -f"
echo ""
echo "Configuration file:"
echo "  /etc/power-mgmt/power-mgmt.conf"
echo ""
