#!/bin/bash
# Brief wire sniff on ttyOP_4 — stops SignalK, reads raw bytes, restarts.
# Run during stall (before restart) or as healthy baseline. See docs/wind_post_boot_ingest_stall.md §B.

set -euo pipefail
mkdir -p /home/pi/wind-health/incidents
TS=$(date +%Y%m%d-%H%M%S)
OUT="/home/pi/wind-health/incidents/${TS}-wire-sniff.txt"
PORT="${WIND_PORT:-/dev/ttyOP_4}"
DURATION="${SNIFF_SEC:-5}"

{
  echo "=== wire sniff $TS ==="
  date -Is
  uptime
  echo "=== signalk before ==="
  systemctl is-active signalk.service || true
  echo "=== lsof $PORT before ==="
  lsof "$PORT" 2>/dev/null || echo "none"
  echo "=== stopping signalk ==="
  sudo systemctl stop signalk.service signalk.socket 2>/dev/null || sudo systemctl stop signalk.service
  sleep 1
  echo "=== lsof $PORT after stop ==="
  lsof "$PORT" 2>/dev/null || echo "none (expected)"
  echo "=== raw read ${DURATION}s on $PORT ==="
  stty -F "$PORT" 4800 raw -echo 2>/dev/null || true
  timeout "$DURATION" cat "$PORT" | head -c 4096 | tee /tmp/wire-sniff-raw.bin | od -c | head -30
  echo "=== grep WIMWV in capture ==="
  strings /tmp/wire-sniff-raw.bin | grep -E '^\$WIMWV|^\$IIWMV' | head -10 || echo "NO_MWV_LINES"
  echo "=== byte count ==="
  wc -c /tmp/wire-sniff-raw.bin
  echo "=== starting signalk ==="
  sudo systemctl start signalk.service
  sleep 3
  systemctl is-active signalk.service || true
} | tee "$OUT"

echo "Saved: $OUT"
