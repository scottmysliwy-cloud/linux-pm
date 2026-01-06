#!/bin/bash
# Dependency checker and installer for Linux Power Management System

set -e

# Colors for output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
NC='\033[0m' # No Color

# Print functions
print_info() {
    echo -e "${GREEN}[INFO]${NC} $1"
}

print_warn() {
    echo -e "${YELLOW}[WARN]${NC} $1"
}

print_error() {
    echo -e "${RED}[ERROR]${NC} $1"
}

# Detect OS and package manager
detect_os() {
    if [ -f /etc/os-release ]; then
        . /etc/os-release
        OS=$ID
        VERSION=$VERSION_ID
    else
        print_error "Cannot detect OS"
        exit 1
    fi

    print_info "Detected OS: $OS $VERSION"
}

# Check if command exists
command_exists() {
    command -v "$1" >/dev/null 2>&1
}

# Check if package is installed
package_installed() {
    local pkg=$1

    case $OS in
        ubuntu|debian|linuxmint|pop)
            dpkg -l | grep -q "^ii  $pkg"
            ;;
        arch|manjaro|archarm|endeavouros)
            pacman -Q "$pkg" >/dev/null 2>&1
            ;;
        fedora|rhel|centos|rocky|almalinux)
            rpm -q "$pkg" >/dev/null 2>&1
            ;;
        *)
            return 1
            ;;
    esac
}

# Install packages
install_packages() {
    local packages=("$@")

    print_info "Installing packages: ${packages[*]}"

    case $OS in
        ubuntu|debian|linuxmint|pop)
            sudo apt-get update
            sudo apt-get install -y "${packages[@]}"
            ;;
        arch|manjaro|archarm|endeavouros)
            sudo pacman -S --noconfirm "${packages[@]}"
            ;;
        fedora|rhel|centos|rocky|almalinux)
            sudo dnf install -y "${packages[@]}"
            ;;
        *)
            print_error "Unsupported OS: $OS"
            return 1
            ;;
    esac
}

# Check and install build tools
check_build_tools() {
    print_info "Checking build tools..."

    local missing=()

    if ! command_exists gcc; then
        missing+=("gcc")
    fi

    if ! command_exists make; then
        missing+=("make")
    fi

    if [ ${#missing[@]} -gt 0 ]; then
        print_warn "Missing build tools: ${missing[*]}"

        case $OS in
            ubuntu|debian|linuxmint|pop)
                install_packages build-essential
                ;;
            arch|manjaro|archarm|endeavouros)
                install_packages base-devel
                ;;
            fedora|rhel|centos|rocky|almalinux)
                install_packages gcc make
                ;;
        esac
    else
        print_info "Build tools: OK"
    fi
}

# Check and install kernel headers
check_kernel_headers() {
    print_info "Checking kernel headers..."

    local kernel_ver=$(uname -r)
    local headers_path="/lib/modules/$kernel_ver/build"

    if [ ! -d "$headers_path" ]; then
        print_warn "Kernel headers not found for kernel $kernel_ver"

        case $OS in
            ubuntu|debian|linuxmint|pop)
                install_packages "linux-headers-$kernel_ver" || \
                    install_packages "linux-headers-generic"
                ;;
            arch|manjaro|archarm|endeavouros)
                install_packages "linux-headers"
                ;;
            fedora|rhel|centos|rocky|almalinux)
                install_packages "kernel-devel" "kernel-headers"
                ;;
        esac
    else
        print_info "Kernel headers: OK"
    fi
}

# Check and install libconfig
check_libconfig() {
    print_info "Checking libconfig..."

    local installed=false

    case $OS in
        ubuntu|debian|linuxmint|pop)
            if package_installed "libconfig-dev" || [ -f /usr/include/libconfig.h ]; then
                installed=true
            fi
            ;;
        arch|manjaro|archarm|endeavouros)
            if package_installed "libconfig" || [ -f /usr/include/libconfig.h ]; then
                installed=true
            fi
            ;;
        fedora|rhel|centos|rocky|almalinux)
            if package_installed "libconfig-devel" || [ -f /usr/include/libconfig.h ]; then
                installed=true
            fi
            ;;
    esac

    if [ "$installed" = false ]; then
        print_warn "libconfig not found"

        case $OS in
            ubuntu|debian|linuxmint|pop)
                install_packages libconfig-dev
                ;;
            arch|manjaro|archarm|endeavouros)
                install_packages libconfig
                ;;
            fedora|rhel|centos|rocky|almalinux)
                install_packages libconfig-devel
                ;;
        esac
    else
        print_info "libconfig: OK"
    fi
}

# Check optional dependencies
check_optional() {
    print_info "Checking optional dependencies..."

    # Check for ZFS
    if command_exists zpool; then
        print_info "ZFS: OK (zpool found)"
    else
        print_warn "ZFS: Not installed (ZFS features will not work)"
        echo "         Install with: sudo apt install zfsutils-linux (Ubuntu)"
        echo "                      sudo pacman -S zfs-linux (Arch)"
    fi

    # Check for systemd
    if command_exists systemctl; then
        print_info "systemd: OK"
    else
        print_warn "systemd: Not found (service integration will not work)"
    fi
}

# Main function
main() {
    echo "=========================================="
    echo "  Dependency Checker for Power Management"
    echo "=========================================="
    echo ""

    # Detect OS
    detect_os
    echo ""

    # Check dependencies
    check_build_tools
    check_kernel_headers
    check_libconfig
    echo ""

    # Check optional dependencies
    check_optional
    echo ""

    # Summary
    echo "=========================================="
    print_info "Dependency check complete!"
    echo "=========================================="
    echo ""

    # Verify all critical dependencies
    if command_exists gcc && command_exists make && \
       [ -f /usr/include/libconfig.h ] && \
       [ -d "/lib/modules/$(uname -r)/build" ]; then
        print_info "All required dependencies are installed."
        echo ""
        echo "You can now build the project:"
        echo "  cd $(dirname $(dirname $(readlink -f $0)))"
        echo "  make"
        return 0
    else
        print_error "Some dependencies are still missing."
        echo ""
        echo "Please review the warnings above and install manually if needed."
        return 1
    fi
}

# Run main function
main

exit $?
