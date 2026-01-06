# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Project Overview

This project implements advanced power management for Linux on x86 systems, aiming to achieve Apple-like power efficiency by intelligently shutting down unused hardware components including USB devices, PCI devices, CPU cores, and other subsystems.

**Key capabilities:**
- Dynamic power management of USB controllers and devices
- PCI device power state control (D0-D3)
- CPU core parking and frequency scaling
- Integration with existing Linux power management frameworks (cpufreq, runtime PM)
- May include kernel module development for deeper hardware control

## Architecture

The project consists of three main components:

**1. Kernel Module (`kernel/`):**
- Provides sysfs interface at `/sys/kernel/power_mgmt/`
- Device activity monitoring hooks
- Exposes runtime controls to userspace
- Files: `power_mgmt_main.c`, `power_mgmt.h`, `Makefile`

**2. Userspace Daemon (`daemon/`):**
- Policy engine with configurable rules
- ZFS pool export/import based on activity and battery status
- USB, PCI, and CPU power management (framework in place)
- Unix socket IPC server at `/run/power-mgmt.sock`
- Configuration parser using libconfig
- Main components:
  - `main.c` - Event loop, signal handling, coordination
  - `config.c/h` - Configuration file parsing
  - `ipc.c/h` - Unix socket IPC
  - `zfs_manager.c/h` - ZFS pool management (fully implemented)
  - `battery.c/h` - Battery status monitoring
  - Additional managers: USB, PCI, CPU (stubs for future expansion)

**3. CLI Tool (`cli/`):**
- User interface for daemon control
- Commands: status, profile, zfs export/import, reload
- Communicates with daemon via Unix socket

**Power Management Strategies:**
- **ZFS**: Automatic pool export based on inactivity timeout, battery threshold, system sleep
- **USB**: Autosuspend control via `/sys/bus/usb/devices/*/power/`
- **PCI**: Runtime PM and ASPM via `/sys/bus/pci/devices/*/power/`
- **CPU**: Core parking, governor selection, turbo control via `/sys/devices/system/cpu/`

## Development Commands

### Build All Components

```bash
# Build everything (kernel module, daemon, CLI)
make

# Build individual components
make kernel
make daemon
make cli

# Clean all build artifacts
make clean
```

### Kernel Module Development

```bash
# Build kernel module
cd kernel && make

# Load module
sudo insmod power_mgmt.ko
# or
sudo make load

# Unload module
sudo rmmod power_mgmt
# or
sudo make unload

# Reload module (unload + load)
sudo make reload

# Check kernel logs
sudo dmesg | tail -n 50
sudo journalctl -k -f

# View sysfs interface
cat /sys/kernel/power_mgmt/enabled
cat /sys/kernel/power_mgmt/version
cat /sys/kernel/power_mgmt/active_monitors
```

### Daemon Development

```bash
# Build daemon (requires libconfig)
cd daemon && make

# Run daemon in foreground (for debugging)
sudo ./power-mgmt-daemon -f

# Run with custom config
sudo ./power-mgmt-daemon -f -c /path/to/config.conf

# Check IPC socket
ls -l /run/power-mgmt.sock
```

**Dependencies:**
- Arch Linux: `sudo pacman -S libconfig`
- Debian/Ubuntu: `sudo apt install libconfig-dev`
- Fedora/RHEL: `sudo dnf install libconfig-devel`

### CLI Development

```bash
# Build CLI
cd cli && make

# Test CLI commands
./power-mgmt status
./power-mgmt profile balanced
./power-mgmt zfs export tank
```

### Installation

```bash
# Automated installation
sudo ./scripts/install.sh

# Manual installation
sudo make install

# Uninstall
sudo make uninstall
```

## Critical Considerations

**Safety and Stability:**
- Never power down critical system devices (root storage controller, primary display, etc.)
- Implement safe fallbacks if device re-activation fails
- Ensure proper synchronization when changing power states
- Handle race conditions between device usage and power-down decisions

**Kernel Module Safety:**
- Always clean up resources in module exit function
- Use proper locking mechanisms (spinlocks, mutexes) for shared data
- Validate all userspace input
- Test module unloading thoroughly to prevent kernel panics

**Power Management APIs:**
- Use existing Linux PM frameworks where possible (runtime PM, PM QoS)
- Respect device driver power management callbacks
- Check device capabilities before attempting power state changes
- Monitor for PM-related kernel config options (CONFIG_PM_RUNTIME, CONFIG_CPU_FREQ, etc.)

**Hardware Specifics:**
- Different chipsets have different power management capabilities
- ACPI integration may be required for platform-level power management
- Intel-specific: Intel Speed Shift (HWP), Turbo Boost control
- AMD-specific: Cool'n'Quiet, Turbo Core

**ZFS-Specific Considerations:**
- Never export pools containing `/` (automatically detected and blacklisted)
- Check for open files before export using `/proc/locks`
- Monitor pool I/O via `/proc/spl/kstat/zfs/<pool>/io`
- Use `zpool export` for clean shutdown, `zpool import` to bring back
- Consider systemd .mount units for auto-import on access
- Pool import may require elevated privileges and proper zpool.cache

## Useful System Interfaces

**Kernel Module Interface:**
- `/sys/kernel/power_mgmt/enabled` - Enable/disable monitoring (0 or 1)
- `/sys/kernel/power_mgmt/version` - Module version
- `/sys/kernel/power_mgmt/active_monitors` - Number of active monitors
- `/sys/kernel/power_mgmt/check_interval_ms` - Monitoring interval (100-60000ms)

**ZFS Monitoring:**
- `/proc/spl/kstat/zfs/<pool>/io` - Pool I/O statistics (nread, nwritten)
- `/proc/spl/kstat/zfs/<pool>/state` - Pool state information
- Commands: `zpool status`, `zpool list`, `zpool export`, `zpool import`

**PCI Power Management:**
- `/sys/bus/pci/devices/<device>/power/control` - Set to "auto" for runtime PM
- `/sys/bus/pci/devices/<device>/power_state` - Current power state (D0-D3)
- `/sys/module/pcie_aspm/parameters/policy` - ASPM policy (default, powersave)

**USB Power Management:**
- `/sys/bus/usb/devices/<device>/power/control` - Enable autosuspend (on/auto)
- `/sys/bus/usb/devices/<device>/power/autosuspend_delay_ms` - Suspend delay
- `/sys/bus/usb/devices/<device>/power/runtime_status` - Current PM status

**CPU Power Management:**
- `/sys/devices/system/cpu/cpu*/online` - CPU hotplug (0/1)
- `/sys/devices/system/cpu/cpu*/cpufreq/scaling_governor` - Governor selection
- `/sys/devices/system/cpu/intel_pstate/no_turbo` - Disable turbo (Intel)
- `/sys/devices/system/cpu/cpufreq/boost` - Turbo boost control (AMD)
- `/sys/devices/system/cpu/cpuidle/` - C-state management

**Battery Status:**
- `/sys/class/power_supply/BAT*/capacity` - Battery percentage
- `/sys/class/power_supply/BAT*/status` - Charging/Discharging/Full
- `/sys/class/power_supply/AC*/online` - AC adapter status (0/1)

**Configuration:**
- `/etc/power-mgmt/power-mgmt.conf` - Main configuration file (libconfig format)
- `/run/power-mgmt.sock` - Unix socket for IPC with daemon

**Tools for Testing:**
- `powertop` - Monitor power consumption and identify power-hungry components
- `lspci -vv` - View PCI device capabilities including power management
- `lsusb -v` - View USB device power management capabilities
- `cpupower` - Manipulate CPU frequency and idle state settings
- `turbostat` - Monitor CPU frequency, idle states, and power consumption
- `zpool` - ZFS pool management
- `systemctl` - Service management
