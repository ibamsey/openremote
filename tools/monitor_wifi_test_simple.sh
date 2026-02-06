#!/bin/bash
# Simple WiFi Connection Test Monitor (for Pi-side monitoring)
# Monitors OpenPlotter WiFi AP logs
# Usage: ./tools/monitor_wifi_test_simple.sh

echo "=========================================="
echo "OpenPlotter WiFi AP Log Monitor"
echo "=========================================="
echo ""
echo "Monitoring NetworkManager, hostapd, and dnsmasq logs"
echo "Press Ctrl+C to stop"
echo ""

# Check if running on Pi
if [ ! -f /home/pi/wifi_debug.sh ]; then
    echo "This script should be run on the Raspberry Pi"
    echo "For local monitoring, use: ssh pi@10.42.0.1 '/home/pi/wifi_debug.sh'"
    exit 1
fi

# Use the existing wifi_debug.sh script
/home/pi/wifi_debug.sh
