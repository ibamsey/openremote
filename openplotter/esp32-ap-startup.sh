#!/bin/bash
# OpenPlotter ESP32 AP Startup Script
# Ensures ESP32-compatible AP settings are applied on boot.
#
# Note: This script is deprecated in favor of openplotter-boot.sh
# which handles both AP and STA configuration.
# This script is kept for backward compatibility.
#
# See openplotter/README.md for the recommended boot script.

echo "Starting ESP32-compatible AP configuration check..."

# Wait for NetworkManager to be ready
sleep 10

# Check if AP is configured correctly
AP_CONFIGURED=$(nmcli connection show OpenPlotter-Hotspot 2>/dev/null | grep "802-11-wireless-security.key-mgmt" | grep "wpa-psk")

if [ -z "$AP_CONFIGURED" ]; then
    echo "ESP32 AP settings not found. Applying configuration..."
    /home/pi/esp32-ap-config.sh
else
    echo "ESP32 AP settings already configured."
fi

# Ensure AP is active on wlan1
AP_ACTIVE=$(nmcli device status | grep "wlan1.*connected.*OpenPlotter-Hotspot")

if [ -z "$AP_ACTIVE" ]; then
    echo "Activating ESP32-compatible AP on wlan1..."
    nmcli connection up OpenPlotter-Hotspot
else
    echo "ESP32-compatible AP already active on wlan1."
fi

echo "ESP32 AP startup check complete."

