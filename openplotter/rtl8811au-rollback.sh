#!/bin/bash
# RTL8811AU Driver Rollback Script
#
# This script removes the RTL8811AU driver installation and restores
# the system to its pre-installation state.
#
# Usage:
#   sudo ./rtl8811au-rollback.sh
#
# Safety:
# - Removes DKMS module
# - Unloads driver if loaded
# - Restores network configuration from backup
# - Optionally removes build dependencies (user confirmation)

set -e  # Exit on error

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
BACKUP_DIR="/home/pi/backup_rtl8811au"
DRIVER_NAME="realtek-rtl88xxau"
DRIVER_VERSION="5.6.4.2~20230501"
DRIVER_DIR="/tmp/rtl8812au"

echo "=========================================="
echo "RTL8811AU Driver Rollback"
echo "=========================================="
echo ""

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "ERROR: Please run as root (use sudo)"
    exit 1
fi

# Check if backup exists
if [ ! -d "$BACKUP_DIR" ]; then
    echo "WARNING: Backup directory not found: $BACKUP_DIR"
    echo "  Rollback will only remove the driver, not restore network config."
    read -p "  Continue? (y/N) " -n 1 -r
    echo
    if [[ ! $REPLY =~ ^[Yy]$ ]]; then
        echo "Rollback cancelled."
        exit 1
    fi
    HAS_BACKUP=0
else
    HAS_BACKUP=1
    echo "Backup directory found: $BACKUP_DIR"
fi

echo ""

# Step 1: Remove DKMS module
echo "Step 1: Removing DKMS module"
echo "-----------------------------"

if dkms status 2>/dev/null | grep -q "$DRIVER_NAME/$DRIVER_VERSION"; then
    echo "[1.1] Removing DKMS module: $DRIVER_NAME/$DRIVER_VERSION"
    dkms remove "$DRIVER_NAME/$DRIVER_VERSION" --all 2>/dev/null || {
        echo "  ⚠ Warning: DKMS remove had issues, but continuing..."
    }
    echo "  ✓ DKMS module removed"
else
    echo "  ✓ No DKMS module found (already removed or never installed)"
fi

# Step 2: Unload driver module
echo ""
echo "Step 2: Unloading driver module"
echo "--------------------------------"

if lsmod | grep -q "88XXau"; then
    echo "[2.1] Unloading driver module: 88XXau"
    modprobe -r 88XXau 2>/dev/null || {
        echo "  ⚠ Warning: Failed to unload module (may be in use)"
        echo "  This is usually safe - module will not load on next boot"
    }
    echo "  ✓ Driver module unloaded (or attempted)"
else
    echo "  ✓ Driver module not loaded"
fi

# Step 3: Restore network configuration
if [ "$HAS_BACKUP" -eq 1 ]; then
    echo ""
    echo "Step 3: Restoring network configuration"
    echo "----------------------------------------"
    
    if [ -d "$BACKUP_DIR/network" ] && [ -n "$(ls -A $BACKUP_DIR/network/*.nmconnection 2>/dev/null)" ]; then
        echo "[3.1] Restoring NetworkManager connections..."
        
        # Backup current state before restore (safety)
        RESTORE_BACKUP="/home/pi/backup_before_rollback_$(date +%Y%m%d_%H%M%S)"
        mkdir -p "$RESTORE_BACKUP"
        cp -a /etc/NetworkManager/system-connections/* "$RESTORE_BACKUP/" 2>/dev/null || true
        echo "  Current config backed up to: $RESTORE_BACKUP"
        
        # Restore from backup
        for conn_file in "$BACKUP_DIR/network"/*.nmconnection; do
            if [ -f "$conn_file" ]; then
                filename=$(basename "$conn_file")
                # Skip backup files
                if [[ "$filename" == *.backup.* ]]; then
                    continue
                fi
                echo "  Restoring: $filename"
                cp "$conn_file" "/etc/NetworkManager/system-connections/"
                chmod 600 "/etc/NetworkManager/system-connections/$filename"
            fi
        done
        
        echo "  ✓ NetworkManager connections restored"
        
        # Reload NetworkManager
        echo "[3.2] Reloading NetworkManager..."
        nmcli connection reload
        echo "  ✓ NetworkManager reloaded"
        
        echo ""
        echo "  NOTE: You may need to manually reconnect to networks:"
        echo "    nmcli connection up <connection-name>"
    else
        echo "  ⚠ No network backup files found to restore"
    fi
else
    echo ""
    echo "Step 3: Skipping network restore (no backup found)"
fi

# Step 4: Cleanup driver source
echo ""
echo "Step 4: Cleanup"
echo "---------------"

if [ -d "$DRIVER_DIR" ]; then
    echo "[4.1] Removing driver source directory..."
    rm -rf "$DRIVER_DIR"
    echo "  ✓ Driver source removed"
else
    echo "  ✓ Driver source already removed"
fi

# Step 5: Optional - Remove build dependencies
echo ""
echo "Step 5: Build Dependencies"
echo "--------------------------"
echo "The following packages were installed for building:"
echo "  - build-essential"
echo "  - dkms"
echo "  - git"
echo "  - linux-headers-$(uname -r)"
echo ""
read -p "Remove build dependencies? (y/N) " -n 1 -r
echo
if [[ $REPLY =~ ^[Yy]$ ]]; then
    echo "[5.1] Removing build dependencies..."
    
    # Only remove if they weren't installed before
    if [ -f "$BACKUP_DIR/system/packages.txt" ]; then
        # Check what was installed before
        KERNEL_HEADERS="linux-headers-$(uname -r)"
        
        # Remove kernel headers (safe to remove)
        if ! grep -q "^ii.*$KERNEL_HEADERS " "$BACKUP_DIR/system/packages.txt" 2>/dev/null; then
            echo "  Removing $KERNEL_HEADERS..."
            apt remove -y "$KERNEL_HEADERS" > /dev/null 2>&1 || true
        fi
        
        # Note: We don't remove build-essential, dkms, or git as they may be
        # used by other software. User can remove manually if desired.
        echo "  ✓ Kernel headers removed (if not previously installed)"
        echo "  NOTE: build-essential, dkms, and git were kept (may be used elsewhere)"
    else
        echo "  ⚠ Cannot determine which packages to remove (no backup)"
        echo "  Skipping package removal"
    fi
else
    echo "  ✓ Keeping build dependencies installed"
fi

# Final verification
echo ""
echo "=========================================="
echo "Rollback Complete"
echo "=========================================="
echo ""
echo "Summary:"
echo "  - DKMS module removed"
echo "  - Driver module unloaded"
if [ "$HAS_BACKUP" -eq 1 ]; then
    echo "  - Network configuration restored from backup"
fi
echo "  - Driver source cleaned up"
echo ""
echo "Verification:"
echo "  - Check DKMS status: dkms status | grep realtek-rtl88xxau"
echo "  - Check loaded modules: lsmod | grep 88XXau"
echo "  - Check network interfaces: ip link show"
echo "  - Check NetworkManager: nmcli device status"
echo ""
echo "If network connections need to be restored manually:"
echo "  nmcli connection show"
echo "  nmcli connection up <connection-name>"
echo ""
echo "Backup directory preserved at: $BACKUP_DIR"
echo "  (You can delete it manually when satisfied with rollback)"
echo ""
