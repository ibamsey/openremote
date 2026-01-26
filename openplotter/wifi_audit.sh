#!/bin/bash
# wifi_audit.sh - Capture current WiFi configuration on OpenPlotter RPi
# Usage: ./wifi_audit.sh | tee wifi_audit_$(date +%Y%m%d_%H%M%S).txt

echo "========================================"
echo "OpenPlotter WiFi Configuration Audit"
echo "Date: $(date -Iseconds)"
echo "Hostname: $(hostname)"
echo "========================================"

echo ""
echo "=== 1. NETWORK INTERFACES ==="
ip link show
echo ""
ip addr show

echo ""
echo "=== 2. WIFI INTERFACE STATUS ==="
iwconfig 2>/dev/null || echo "iwconfig not available"
echo ""
if command -v iw >/dev/null 2>&1; then
    iw dev
else
    echo "iw not available"
fi

echo ""
echo "=== 3. CURRENT WIFI CONNECTION ==="
nmcli device wifi list
echo ""
nmcli connection show --active

echo ""
echo "=== 4. ALL NETWORKMANAGER CONNECTIONS ==="
nmcli connection show

echo ""
echo "=== 5. AP/HOTSPOT CONFIGURATION ==="
for conn in $(nmcli -t -f NAME connection show | grep -i -E 'hotspot|openplotter|ap'); do
    echo "--- Connection: $conn ---"
    nmcli connection show "$conn" 2>/dev/null
done

echo ""
echo "=== 6. WIFI SECURITY SETTINGS ==="
for conn in $(nmcli -t -f NAME,TYPE connection show | grep wireless | cut -d: -f1); do
    echo "--- $conn Security ---"
    nmcli -s connection show "$conn" 2>/dev/null | grep -E 'wifi-sec|802-11-wireless-security'
done

echo ""
echo "=== 7. CHANNEL AND FREQUENCY ==="
if command -v iw >/dev/null 2>&1; then
    iw dev wlan0 info 2>/dev/null || echo "wlan0 not available"
else
    echo "iw not available"
fi

echo ""
echo "=== 8. HOSTAPD CONFIG (if used) ==="
if systemctl is-active --quiet hostapd; then
    echo "hostapd is ACTIVE"
    cat /etc/hostapd/hostapd.conf 2>/dev/null | grep -E 'channel|hw_mode|ieee80211|wpa'
else
    echo "hostapd is NOT active (NetworkManager likely managing AP)"
fi

echo ""
echo "=== 9. DHCP SERVER (dnsmasq) ==="
if systemctl is-active --quiet dnsmasq; then
    echo "dnsmasq is ACTIVE"
    cat /etc/dnsmasq.conf 2>/dev/null | grep -v '^#' | grep -v '^$'
else
    echo "dnsmasq status:"
    systemctl status dnsmasq --no-pager 2>/dev/null | head -5
fi

echo ""
echo "=== 10. REGULATORY DOMAIN ==="
if command -v iw >/dev/null 2>&1; then
    iw reg get
else
    echo "iw not available"
fi

echo ""
echo "=== 11. WIFI DRIVER INFO ==="
lsmod | grep -E 'brcm|wifi|80211'

echo ""
echo "=== 12. POWER MANAGEMENT STATUS ==="
iwconfig wlan0 2>/dev/null | grep -i power

echo ""
echo "=== 13. RECENT WIFI ERRORS (last 30 lines) ==="
journalctl -u NetworkManager --no-pager -n 100 2>/dev/null | grep -i -E 'error|fail|warn|disconnect' | tail -30

echo ""
echo "========================================"
echo "Audit Complete"
echo "========================================"

