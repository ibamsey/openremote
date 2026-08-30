#!/usr/bin/env bash
# Diagnose SignalK serial ingest on wind port
set -euo pipefail

API="http://localhost:3000/signalk/v1/api/vessels/self"
DEV="/dev/ttyAMA4"

echo "=== $(date) wind ingest diagnostic ==="

echo "=== port owner ==="
lsof "$DEV" 2>/dev/null || echo "not open"

echo "=== signalk active ==="
systemctl is-active signalk.service

echo "=== stop signalk, raw sniff 6s ==="
sudo systemctl stop signalk.service signalk.socket
sleep 1
python3 /home/pi/pi-sniff-wind.py <<<'export SNIFF_SECONDS=6' 2>/dev/null || SNIFF_SECONDS=6 python3 /home/pi/pi-sniff-wind.py
# pi-sniff-wind stops/starts signalk itself - need fixed version
