#!/bin/bash
# OpenPlotter ESP32-Compatible WiFi AP Configuration Script
# This script configures the OpenPlotter AP with settings optimized for ESP32 devices.
#
# Notes:
# - This is NOT part of the standard OpenPlotter distribution; it is a project helper script.
# - It uses NetworkManager (nmcli) and assumes the AP connection is named "OpenPlotter-Hotspot".
# - It creates a backup of the nmconnection file before changing settings.
#
# Usage:
#   sudo ./esp32-ap-config.sh

echo "Configuring OpenPlotter AP for ESP32 compatibility..."

# Check if running as root
if [ "$EUID" -ne 0 ]; then
    echo "Please run as root (use sudo)"
    exit 1
fi

# Backup current configuration
echo "Backing up current AP configuration..."
cp /etc/NetworkManager/system-connections/OpenPlotter-Hotspot.nmconnection \
   /etc/NetworkManager/system-connections/OpenPlotter-Hotspot.nmconnection.backup.$(date +%Y%m%d_%H%M%S)

# Apply ESP32-compatible settings
echo "Applying ESP32-compatible AP settings..."

# Basic connection settings
#
# IMPORTANT: single-AP mode (no concurrent AP+STA).
# Run the hotspot on wlan1 (USB adapter) for better stability and isolation.
# This allows wlan0 (built-in) to be used for STA mode (internet) without conflicts.
#
# Also: do NOT rename the connection id here. Keeping the connection name stable
# makes future automation and debugging simpler.
nmcli connection modify OpenPlotter-Hotspot connection.interface-name wlan1
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless.mode ap
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless.ssid "OpenPlotter"
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless.hidden no

# 2.4GHz band settings
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless.band bg
# IMPORTANT: Fixed channel to avoid ESP32 connection failures caused by channel mismatch.
# Project baseline: channel 1.
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless.channel 1

# Security settings (WPA2-PSK with CCMP only)
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.key-mgmt wpa-psk
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.proto rsn
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.pairwise ccmp
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.group ccmp
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.auth-alg open
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.pmf 0
# Default password "12345678" - CHANGE THIS in your configuration for production use
# This is an example/default password for development purposes only
nmcli connection modify OpenPlotter-Hotspot 802-11-wireless-security.psk "12345678"

# IP settings (NAT sharing)
nmcli connection modify OpenPlotter-Hotspot ipv4.method shared
nmcli connection modify OpenPlotter-Hotspot ipv6.method ignore

# Ensure the virtual AP interface service is not used (wlan9 creator).
echo "Disabling virtual AP interface service (create_ap_interface.service)..."
systemctl disable --now create_ap_interface.service 2>/dev/null || true

# Reload NetworkManager configuration
echo "Reloading NetworkManager configuration..."
nmcli connection reload

sleep 2

# Activate the connection
echo "Activating ESP32-compatible AP..."
nmcli connection up OpenPlotter-Hotspot

# Verify configuration
echo "Verifying configuration..."
echo "AP Status:"
nmcli device status | grep wlan1 || nmcli device status | grep wlan
echo ""
echo "AP Details:"
iwconfig wlan1 2>/dev/null || echo "iwconfig not available"
echo ""
echo "Configuration Summary:"
echo "- SSID: OpenPlotter"
echo "- Password: 12345678 (default - CHANGE for production use)"
echo "- Security: WPA2-PSK (RSN) with CCMP only"
echo "- Band: 2.4GHz"
echo "- Channel: 1 (configured)"
echo "- PMF: Disabled"
echo "- SSID: Visible"
echo ""
echo "ESP32-compatible AP configuration complete!"
echo "Settings are now persistent and will survive reboots."

