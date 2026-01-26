#!/bin/bash
# OpenPlotter ESP32 AP Settings Restore Script
# This script restores the ESP32-compatible AP settings if they get changed.
#
# Usage:
#   sudo ./esp32-ap-restore.sh

echo "Restoring ESP32-compatible AP settings..."

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "Please run as root (use sudo)"
    exit 1
fi

# Check if configuration file exists
if [ ! -f "/home/pi/esp32-ap-config.sh" ]; then
    echo "Error: esp32-ap-config.sh not found!"
    echo "Please ensure the configuration script is in /home/pi/"
    exit 1
fi

# Run the configuration script
echo "Running ESP32 AP configuration..."
/home/pi/esp32-ap-config.sh

echo "ESP32 AP settings restored successfully!"
echo ""
echo "To verify the settings are working:"
echo "1. Check AP status: nmcli device status | grep wlan1"
echo "2. Check active connections: nmcli connection show --active"
echo "3. Test ESP32 connection to 'OpenPlotter' network"
echo ""
echo "Settings will persist across reboots."

