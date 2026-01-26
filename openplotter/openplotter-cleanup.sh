#!/bin/bash
# OpenPlotter Cleanup Script
# Removes temporary files from driver installation while preserving build tools
#
# Usage:
#   sudo ./openplotter-cleanup.sh

echo "=========================================="
echo "OpenPlotter Cleanup"
echo "=========================================="

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "Please run as root (use sudo)"
    exit 1
fi

echo "This script will:"
echo "  - Remove temporary driver source files from /tmp"
echo "  - Remove test clone directories"
echo "  - Keep build tools (gcc, make, dkms, etc.)"
echo "  - Keep driver source in /usr/src (required for DKMS)"
echo "  - Keep backup directory (for rollback capability)"
echo ""

read -p "Continue? (y/N): " -n 1 -r
echo
if [[ ! $REPLY =~ ^[Yy]$ ]]; then
    echo "Cleanup cancelled."
    exit 0
fi

echo ""
echo "Cleaning up temporary files..."

# Remove temp driver source
if [ -d "/tmp/rtl8812au" ]; then
    echo "  Removing /tmp/rtl8812au..."
    rm -rf /tmp/rtl8812au
    echo "  ✓ Removed"
fi

# Remove test clones
if [ -d "/tmp/test-clone" ] || [ -d "/tmp/test-clone2" ]; then
    echo "  Removing test clone directories..."
    rm -rf /tmp/test-clone /tmp/test-clone2 2>/dev/null
    echo "  ✓ Removed"
fi

# Remove installation logs (optional)
if [ -f "/tmp/rtl8811au_install.log" ] || [ -f "/tmp/rtl8811au_install_run2.log" ]; then
    echo "  Removing installation logs..."
    rm -f /tmp/rtl8811au_install*.log
    echo "  ✓ Removed"
fi

echo ""
echo "=========================================="
echo "Cleanup Complete"
echo "=========================================="
echo ""
echo "Preserved:"
echo "  ✓ Build tools (gcc, make, dkms, build-essential)"
echo "  ✓ Driver source in /usr/src (required for DKMS)"
echo "  ✓ Backup directory: /home/pi/backup_rtl8811au"
echo "  ✓ Installed driver module"
echo ""
echo "Removed:"
echo "  ✓ Temporary driver source from /tmp"
echo "  ✓ Test clone directories"
echo "  ✓ Installation logs"
echo ""
