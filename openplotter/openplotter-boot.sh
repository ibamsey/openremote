#!/bin/bash
# OpenPlotter Boot Configuration Script
# Ensures correct WiFi configuration on boot:
#   - wlan1 (USB adapter): OpenPlotter AP for ESP32
#   - wlan0 (built-in): Auto-connect to mobile hotspot when available
#
# This script should be run at boot via systemd (see README.md)
#
# Usage:
#   sudo ./openplotter-boot.sh

echo "=========================================="
echo "OpenPlotter Boot Configuration"
echo "=========================================="

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "Please run as root (use sudo)"
    exit 1
fi

# Wait for NetworkManager to be ready
echo "Waiting for NetworkManager..."
sleep 5

# Ensure wlan1 (USB adapter) is configured for AP mode
echo ""
echo "Configuring wlan1 (USB adapter) for ESP32 AP..."

# Check if OpenPlotter-Hotspot connection exists
if nmcli connection show "OpenPlotter-Hotspot" >/dev/null 2>&1; then
    # Verify it's configured for wlan1
    CURRENT_INTERFACE=$(nmcli connection show "OpenPlotter-Hotspot" | grep "connection.interface-name" | awk '{print $2}')
    
    if [ "$CURRENT_INTERFACE" != "wlan1" ]; then
        echo "  Updating OpenPlotter-Hotspot to use wlan1..."
        nmcli connection modify "OpenPlotter-Hotspot" connection.interface-name wlan1
    fi
    
    # Ensure AP is active
    if ! nmcli device status | grep -q "wlan1.*connected.*OpenPlotter-Hotspot"; then
        echo "  Activating OpenPlotter AP on wlan1..."
        nmcli connection up "OpenPlotter-Hotspot" || echo "  Warning: Failed to activate AP"
    else
        echo "  ✓ OpenPlotter AP already active on wlan1"
    fi
else
    echo "  Warning: OpenPlotter-Hotspot connection not found"
    echo "  Run: sudo /home/pi/esp32-ap-config.sh"
fi

# Configure wlan0 (built-in) for STA mode with auto-connect
echo ""
echo "Configuring wlan0 (built-in) for STA mode..."

# Check if wlan0 has any active connection
WLAN0_STATE=$(nmcli device status | grep "^wlan0" | awk '{print $3}')

if [ "$WLAN0_STATE" = "disconnected" ] || [ "$WLAN0_STATE" = "unavailable" ]; then
    echo "  wlan0 is disconnected, checking for saved connections..."
    
    # List available WiFi networks
    echo "  Scanning for available networks..."
    nmcli device wifi rescan ifname wlan0 2>/dev/null || true
    sleep 2
    
    # Check if there are any saved connections for wlan0
    SAVED_CONNECTIONS=$(nmcli connection show | grep -v "OpenPlotter-Hotspot" | grep -E "wifi|802-11-wireless" | awk '{print $1}')
    
    if [ -n "$SAVED_CONNECTIONS" ]; then
        echo "  Found saved connections, attempting to connect..."
        for CONN in $SAVED_CONNECTIONS; do
            # Try to activate the connection
            if nmcli connection up "$CONN" ifname wlan0 2>/dev/null; then
                echo "  ✓ Connected wlan0 to: $CONN"
                break
            fi
        done
    else
        echo "  No saved connections found for wlan0"
        echo "  To connect to a mobile hotspot, run:"
        echo "    nmcli device wifi connect \"NETWORK_NAME\" password \"PASSWORD\" ifname wlan0"
    fi
else
    echo "  ✓ wlan0 is already connected: $WLAN0_STATE"
fi

# Ensure wlan0 connections have auto-connect enabled
echo ""
echo "Ensuring wlan0 connections have auto-connect enabled..."
for CONN in $(nmcli connection show | grep -v "OpenPlotter-Hotspot" | grep -E "wifi|802-11-wireless" | awk '{print $1}'); do
    AUTO_CONNECT=$(nmcli connection show "$CONN" | grep "connection.autoconnect" | awk '{print $2}')
    if [ "$AUTO_CONNECT" != "yes" ]; then
        echo "  Enabling auto-connect for: $CONN"
        nmcli connection modify "$CONN" connection.autoconnect yes
    fi
done

echo ""
echo "=========================================="
echo "Boot Configuration Complete"
echo "=========================================="
echo ""
echo "Current network status:"
nmcli device status | grep -E "wlan0|wlan1"
echo ""
echo "Active connections:"
nmcli connection show --active | grep -E "wifi|802-11-wireless"
echo ""
