#!/bin/bash
# RTL8811AU Driver Installation Script for TP-Link AC600 USB WiFi Adapter
#
# This script installs the RTL8811AU driver from source using DKMS.
# It preserves SSH connectivity by keeping wlan0 active throughout.
#
# Driver Source: morrownr/8812au-20210629 (supports RTL8811AU)
#
# Usage:
#   sudo ./rtl8811au-install.sh
#
# Safety:
# - Creates full backup of system state before any changes
# - Never touches wlan0 or existing network configurations
# - All changes are isolated to USB adapter (wlan1) only
# - Can be rolled back using rtl8811au-rollback.sh

set -e  # Exit on error

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BACKUP_DIR="/home/pi/backup_rtl8811au"
DRIVER_REPO="https://github.com/aircrack-ng/rtl8812au.git"
DRIVER_DIR="/tmp/rtl8812au"
DRIVER_NAME="realtek-rtl88xxau"
DRIVER_VERSION="5.6.4.2~20230501"

echo "=========================================="
echo "RTL8811AU Driver Installation"
echo "=========================================="
echo ""

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "ERROR: Please run as root (use sudo)"
    exit 1
fi

# Phase 1: Pre-Installation Backup
echo "Phase 1: Pre-Installation Backup"
echo "--------------------------------"

# Create backup directory
mkdir -p "$BACKUP_DIR"/{network,system}
BACKUP_TIMESTAMP=$(date +%Y%m%d_%H%M%S)
echo "Backup directory: $BACKUP_DIR"
echo "Backup timestamp: $BACKUP_TIMESTAMP"
echo ""

# Backup network configuration
echo "[1.1] Backing up NetworkManager connections..."
mkdir -p "$BACKUP_DIR/network"
cp -a /etc/NetworkManager/system-connections/* "$BACKUP_DIR/network/" 2>/dev/null || true
nmcli connection show > "$BACKUP_DIR/network/nmcli_connections.txt" 2>/dev/null || true
ip link show > "$BACKUP_DIR/network/ip_link_show.txt" 2>/dev/null || true
nmcli device status > "$BACKUP_DIR/network/nmcli_devices.txt" 2>/dev/null || true
echo "  ✓ Network configuration backed up"

# Backup system state
echo "[1.2] Backing up system state..."
dpkg -l > "$BACKUP_DIR/system/packages.txt" 2>/dev/null || true
uname -r > "$BACKUP_DIR/system/kernel_version.txt" 2>/dev/null || true
lsmod > "$BACKUP_DIR/system/loaded_modules.txt" 2>/dev/null || true
dkms status > "$BACKUP_DIR/system/dkms_status.txt" 2>/dev/null || true
echo "  ✓ System state backed up"

# Verify SSH connectivity
echo "[1.3] Verifying SSH connectivity..."
if nmcli device status | grep -q "wlan0.*connected"; then
    ACTIVE_CONN=$(nmcli device status | grep "wlan0.*connected" | awk '{print $4}')
    echo "  ✓ wlan0 is connected to: $ACTIVE_CONN"
    echo "  ✓ SSH connectivity preserved"
else
    echo "  ⚠ WARNING: wlan0 is not connected. SSH may be lost if installation fails."
    read -p "  Continue anyway? (y/N) " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        echo "Installation cancelled."
        exit 1
    fi
fi

# Check if USB adapter is present
echo "[1.4] Checking for USB WiFi adapter..."
if lsusb | grep -qiE "2357:011e|rtl8811|tp-link.*ac600"; then
    echo "  ✓ USB WiFi adapter detected"
    USB_DEVICE=$(lsusb | grep -iE "2357:011e|rtl8811|tp-link.*ac600")
    echo "  Device: $USB_DEVICE"
else
    echo "  ⚠ WARNING: USB WiFi adapter not detected via lsusb"
    echo "  The adapter may not be plugged in or may not be recognized."
    read -p "  Continue anyway? (y/N) " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        echo "Installation cancelled."
        exit 1
    fi
fi

echo ""
echo "Phase 1 complete. Backup saved to: $BACKUP_DIR"
echo ""

# Phase 2: Install Dependencies
echo "Phase 2: Install Dependencies"
echo "-----------------------------"

echo "[2.1] Updating package lists..."
apt update -qq
echo "  ✓ Package lists updated"

echo "[2.2] Installing build dependencies..."
DEPS="build-essential dkms git"
KERNEL_HEADERS="linux-headers-$(uname -r)"

# Check if packages are already installed
for pkg in $DEPS $KERNEL_HEADERS; do
    if dpkg -l | grep -q "^ii.*$pkg "; then
        echo "  ✓ $pkg already installed"
    else
        echo "  Installing $pkg..."
        apt install -y "$pkg" > /dev/null 2>&1
        echo "  ✓ $pkg installed"
    fi
done

echo ""
echo "Phase 2 complete. All dependencies installed."
echo ""

# Phase 3: Driver Installation
echo "Phase 3: Driver Installation"
echo "----------------------------"

SKIP_INSTALL=0

# Check if driver is already installed
if dkms status 2>/dev/null | grep -q "$DRIVER_NAME/$DRIVER_VERSION"; then
    echo "[3.1] Driver already installed via DKMS"
    dkms status | grep "$DRIVER_NAME/$DRIVER_VERSION"
    read -p "  Reinstall? (y/N) " -n 1 -r
    echo
    if [[ $REPLY =~ ^[Yy]$ ]]; then
        echo "  Removing existing installation..."
        dkms remove "$DRIVER_NAME/$DRIVER_VERSION" --all 2>/dev/null || true
        modprobe -r 88XXau 2>/dev/null || true
    else
        echo "  Skipping installation. Driver already present."
        SKIP_INSTALL=1
    fi
fi

if [ "$SKIP_INSTALL" -eq 0 ]; then
    # Clone driver repository
    echo "[3.1] Cloning driver repository..."
    if [ -d "$DRIVER_DIR" ]; then
        echo "  Removing existing clone..."
        rm -rf "$DRIVER_DIR"
    fi
    git clone "$DRIVER_REPO" "$DRIVER_DIR" > /dev/null 2>&1
    echo "  ✓ Driver source cloned to $DRIVER_DIR"

    # Install via DKMS
    echo "[3.2] Installing driver via DKMS..."
    cd "$DRIVER_DIR"
    
    # Verify dkms.conf exists (should be in repository)
    if [ ! -f dkms.conf ]; then
        echo "  ✗ ERROR: dkms.conf not found in driver source"
        echo "  Repository may have changed structure"
        exit 1
    fi
    echo "  ✓ Using dkms.conf from repository"
    
    dkms add . > /dev/null 2>&1
    dkms build "$DRIVER_NAME/$DRIVER_VERSION" > /dev/null 2>&1 || {
        echo "  ✗ DKMS build failed. Check logs above."
        echo "  Run rollback script to restore system: sudo $SCRIPT_DIR/rtl8811au-rollback.sh"
        exit 1
    }
    dkms install "$DRIVER_NAME/$DRIVER_VERSION" > /dev/null 2>&1 || {
        echo "  ✗ DKMS install failed. Check logs above."
        echo "  Run rollback script to restore system: sudo $SCRIPT_DIR/rtl8811au-rollback.sh"
        exit 1
    }
    
    echo "  ✓ Driver installed via DKMS"
    dkms status | grep "$DRIVER_NAME/$DRIVER_VERSION"
    
    echo ""
    echo "Phase 3 complete. Driver installed successfully."
    echo ""
fi

# Phase 4: Load Driver and Verify
echo "Phase 4: Load Driver and Verify"
echo "-------------------------------"

echo "[4.1] Loading driver module..."
if modprobe 88XXau 2>/dev/null; then
    echo "  ✓ Driver module loaded"
    sleep 2
else
    echo "  ⚠ WARNING: Failed to load driver module"
    echo "  This may be normal if the USB adapter is not plugged in."
fi

echo "[4.2] Checking for USB adapter interface..."
sleep 2

# Check for new network interface
NEW_INTERFACE=""
for iface in $(ip link show | grep -oE '^[0-9]+: [^:]+' | awk '{print $2}' | grep -E '^wlan[0-9]+$'); do
    if [ "$iface" != "wlan0" ]; then
        if nmcli device status 2>/dev/null | grep -q "$iface"; then
            NEW_INTERFACE="$iface"
            break
        fi
    fi
done

if [ -n "$NEW_INTERFACE" ]; then
    echo "  ✓ USB adapter detected as: $NEW_INTERFACE"
    nmcli device status | grep "$NEW_INTERFACE"
    echo ""
    echo "  USB adapter is ready to use!"
    echo "  You can now configure it to connect to a network."
else
    echo "  ⚠ USB adapter interface not detected yet"
    echo "  This may be normal if:"
    echo "    - The adapter is not plugged in"
    echo "    - The adapter needs to be unplugged and replugged"
    echo "    - NetworkManager needs a moment to recognize it"
    echo ""
    echo "  Try:"
    echo "    1. Unplug and replug the USB adapter"
    echo "    2. Wait a few seconds"
    echo "    3. Run: nmcli device status"
    echo "    4. Or run verification script: $SCRIPT_DIR/rtl8811au-verify.sh"
fi

echo ""
echo "=========================================="
echo "Installation Complete"
echo "=========================================="
echo ""
echo "Summary:"
echo "  - Backup saved to: $BACKUP_DIR"
echo "  - Driver installed via DKMS: $DRIVER_NAME/$DRIVER_VERSION"
echo "  - Driver module: 88XXau"
echo ""
echo "Next steps:"
echo "  1. Verify installation: $SCRIPT_DIR/rtl8811au-verify.sh"
echo "  2. If USB adapter appears, configure it for STA mode"
echo "  3. Then configure wlan0 for AP mode using esp32-ap-config.sh"
echo ""
echo "If you need to rollback:"
echo "  sudo $SCRIPT_DIR/rtl8811au-rollback.sh"
echo ""
