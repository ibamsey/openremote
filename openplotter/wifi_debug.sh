#!/bin/bash
# WiFi debug monitoring for OpenPlotter
# Usage: ./wifi_debug.sh | tee rpi_wifi.log

echo "=== WiFi Debug Monitor Started ==="
echo "Timestamp: $(date -Iseconds)"

# Monitor NetworkManager, hostapd, and DHCP logs
journalctl -f -u NetworkManager -u hostapd -u dnsmasq \
    --output=short-iso | while read line; do
    echo "[RPi] $line"
done

