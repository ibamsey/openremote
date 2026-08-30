#!/bin/bash
# Capture wind stall incident bundle (run on Pi BEFORE restarting SignalK).
# See docs/wind_post_boot_ingest_stall.md

set -euo pipefail
mkdir -p /home/pi/wind-health/incidents
TS=$(date +%Y%m%d-%H%M%S)
OUT="/home/pi/wind-health/incidents/${TS}.txt"
TODAY=$(date +%Y-%m-%d)
LOG=$(ls "/home/pi/.signalk/skserver-raw_${TODAY}"*.log 2>/dev/null | tail -1 || true)

{
  echo "=== capture time ==="
  date -Is
  echo "=== uptime ==="
  uptime
  echo "=== signalk ==="
  systemctl status signalk.service --no-pager || true
  echo "=== lsof ttyAMA4 ==="
  lsof /dev/ttyAMA4 2>/dev/null || echo "none"
  echo "=== log file ==="
  echo "${LOG:-none}"
  if [[ -n "${LOG:-}" && -f "$LOG" ]]; then
    echo "=== MWV count ==="
    grep -c WIMWV "$LOG" || echo 0
    sleep 10
    echo "=== MWV count +10s ==="
    grep -c WIMWV "$LOG" || echo 0
    echo "=== log modify time ==="
    stat -c '%y %s bytes' "$LOG"
  fi
  echo "=== wind API ==="
  curl -sf http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent || echo 404
  echo
  curl -sf http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/angleApparent || echo 404
  echo
  echo "=== opencpn ==="
  pgrep -a opencpn || echo not_running
  echo "=== journal signalk (boot, tail 200) ==="
  journalctl -u signalk -b 0 --no-pager | tail -200
  echo "=== boot audit tail ==="
  tail -40 /home/pi/wind-health/boot-audit.log
} | tee "$OUT"

echo "Saved: $OUT"
