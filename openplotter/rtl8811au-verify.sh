#!/bin/bash
# RTL8811AU Driver Verification Script
#
# This script verifies the RTL8811AU driver installation and USB adapter status.
#
# Usage:
#   ./rtl8811au-verify.sh
#   (No sudo required - only reads system state)

DRIVER_NAME="realtek-rtl88xxau"
DRIVER_VERSION="5.6.4.2~20230501"

echo "=========================================="
echo "RTL8811AU Driver Verification"
echo "=========================================="
echo ""

# Check USB adapter detection
echo "1. USB Adapter Detection"
echo "------------------------"
if lsusb | grep -qiE "2357:011e|rtl8811|tp-link.*ac600"; then
    echo "  ✓ USB adapter detected via lsusb:"
    lsusb | grep -iE "2357:011e|rtl8811|tp-link.*ac600" | sed 's/^/    /'
else
    echo "  ✗ USB adapter NOT detected via lsusb"
    echo "    - Check if adapter is plugged in"
    echo "    - Try unplugging and replugging"
fi
echo ""

# Check DKMS installation
echo "2. DKMS Installation Status"
echo "---------------------------"
DKMS_CMD=""
if command -v dkms >/dev/null 2>&1; then
    DKMS_CMD="dkms"
elif [ -f /usr/sbin/dkms ]; then
    DKMS_CMD="/usr/sbin/dkms"
fi

if [ -n "$DKMS_CMD" ]; then
    if $DKMS_CMD status 2>/dev/null | grep -q "$DRIVER_NAME/$DRIVER_VERSION"; then
        echo "  ✓ Driver installed via DKMS:"
        $DKMS_CMD status | grep "$DRIVER_NAME/$DRIVER_VERSION" | sed 's/^/    /'
    else
    echo "  ✗ Driver NOT found in DKMS"
    echo "    Run installation script: sudo ./rtl8811au-install.sh"
    echo "    (Looking for: $DRIVER_NAME/$DRIVER_VERSION)"
    fi
else
    echo "  ✗ DKMS not installed"
    echo "    Install it: sudo apt install dkms"
fi
echo ""

# Check driver module
echo "3. Driver Module Status"
echo "----------------------"
if lsmod | grep -q "88XXau"; then
    echo "  ✓ Driver module loaded:"
    lsmod | grep "88XXau" | sed 's/^/    /'
    
    # Check module info
    if [ -f /sys/module/88XXau/version ] 2>/dev/null; then
        echo "  Module version: $(cat /sys/module/88XXau/version 2>/dev/null)"
    fi
else
    echo "  ✗ Driver module NOT loaded"
    echo "    Try: sudo modprobe 88XXau"
    echo "    (This is normal if USB adapter is not plugged in)"
fi
echo ""

# Check for USB adapter network interface
echo "4. Network Interface Detection"
echo "------------------------------"
INTERFACES=$(ip link show | grep -oE '^[0-9]+: [^:]+' | awk '{print $2}' | grep -E '^wlan[0-9]+$')
USB_INTERFACE=""

for iface in $INTERFACES; do
    if [ "$iface" != "wlan0" ]; then
        USB_INTERFACE="$iface"
        break
    fi
done

if [ -n "$USB_INTERFACE" ]; then
    echo "  ✓ USB adapter interface detected: $USB_INTERFACE"
    echo ""
    echo "  Interface details:"
    ip link show "$USB_INTERFACE" 2>/dev/null | sed 's/^/    /' || echo "    (interface not available)"
else
    echo "  ✗ USB adapter interface NOT detected"
    echo "    Expected interface: wlan1 (or wlan2, wlan3, etc.)"
    echo ""
    echo "  All WiFi interfaces:"
    ip link show | grep -E '^[0-9]+: wlan' | sed 's/^/    /' || echo "    (none found)"
fi
echo ""

# Check NetworkManager recognition
echo "5. NetworkManager Recognition"
echo "-----------------------------"
if command -v nmcli >/dev/null 2>&1; then
    if [ -n "$USB_INTERFACE" ]; then
        if nmcli device status 2>/dev/null | grep -q "$USB_INTERFACE"; then
            echo "  ✓ NetworkManager recognizes $USB_INTERFACE:"
            nmcli device status | grep "$USB_INTERFACE" | sed 's/^/    /'
        else
            echo "  ⚠ $USB_INTERFACE exists but NetworkManager doesn't recognize it"
        fi
    else
        echo "  ⚠ No USB adapter interface found to check"
    fi
    echo ""
    echo "  All NetworkManager devices:"
    nmcli device status 2>/dev/null | sed 's/^/    /' || echo "    (nmcli not available)"
else
    echo "  ✗ NetworkManager (nmcli) not available"
fi
echo ""

# Check dmesg for driver messages
echo "6. Kernel Messages (dmesg)"
echo "--------------------------"
RECENT_MSGS=$(dmesg | grep -iE "rtl8811|rtl8812|88XXau|2357:011e|wlan1" | tail -10)
if [ -n "$RECENT_MSGS" ]; then
    echo "  Recent driver-related messages:"
    echo "$RECENT_MSGS" | sed 's/^/    /'
else
    echo "  (No recent driver messages in dmesg)"
fi
echo ""

# Summary
echo "=========================================="
echo "Verification Summary"
echo "=========================================="
echo ""

ALL_OK=1

# USB detection
if lsusb | grep -qiE "2357:011e|rtl8811|tp-link.*ac600"; then
    echo "✓ USB adapter: Detected"
else
    echo "✗ USB adapter: NOT detected"
    ALL_OK=0
fi

# DKMS
if [ -n "$DKMS_CMD" ] && $DKMS_CMD status 2>/dev/null | grep -q "$DRIVER_NAME/$DRIVER_VERSION"; then
    echo "✓ DKMS: Installed"
else
    echo "✗ DKMS: NOT installed"
    ALL_OK=0
fi

# Module
if lsmod | grep -q "88XXau"; then
    echo "✓ Driver module: Loaded"
else
    echo "⚠ Driver module: NOT loaded (may be normal if adapter not plugged in)"
fi

# Interface
if [ -n "$USB_INTERFACE" ]; then
    echo "✓ Network interface: $USB_INTERFACE detected"
else
    echo "✗ Network interface: NOT detected"
    ALL_OK=0
fi

echo ""

if [ $ALL_OK -eq 1 ]; then
    echo "✓ All checks passed! USB adapter should be ready to use."
    echo ""
    echo "Next steps:"
    echo "  1. Configure USB adapter for STA mode:"
    echo "     nmcli device wifi connect \"ABBEY5\" password \"YOUR_PASSWORD\" ifname $USB_INTERFACE"
    echo "  2. Then configure wlan0 for AP mode:"
    echo "     sudo ./esp32-ap-config.sh"
else
    echo "⚠ Some checks failed. Review the details above."
    echo ""
    echo "Troubleshooting:"
    echo "  - If USB adapter not detected: unplug and replug"
    echo "  - If DKMS not installed: run installation script"
    echo "  - If module not loaded: sudo modprobe 88XXau"
    echo "  - If interface not detected: wait a few seconds and check again"
fi
echo ""
