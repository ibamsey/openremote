#!/bin/bash
# Run once ~60s after reboot: detect stall, capture incident + wire sniff if stalled.
# Usage: rca-post-reboot-check.sh [wait_seconds]

set -euo pipefail
WAIT="${1:-0}"
if [[ "$WAIT" -gt 0 ]]; then
  sleep "$WAIT"
fi

TODAY=$(date +%Y-%m-%d)
LOG=$(ls "/home/pi/.signalk/skserver-raw_${TODAY}"*.log 2>/dev/null | tail -1 || true)
TS=$(date +%Y%m%d-%H%M%S)
OUT="/home/pi/wind-health/incidents/${TS}-post-reboot-check.txt"

C1=0
C2=0
if [[ -n "$LOG" && -f "$LOG" ]]; then
  C1=$(grep -c WIMWV "$LOG" 2>/dev/null || echo 0)
  sleep 10
  C2=$(grep -c WIMWV "$LOG" 2>/dev/null || echo 0)
fi
DELTA=$((C2 - C1))
API=$(curl -sf http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent 2>/dev/null && echo OK || echo 404)

{
  echo "=== post-reboot check $TS ==="
  date -Is
  uptime
  echo "signalk=$(systemctl is-active signalk.service 2>/dev/null || echo unknown)"
  echo "log=$LOG"
  echo "MWV count: $C1 -> $C2 (delta $DELTA / 10s)"
  echo "wind API: $API"
  lsof /dev/ttyAMA4 2>/dev/null || echo "lsof: none"
} | tee "$OUT"

if [[ "$DELTA" -lt 50 ]] || [[ "$API" == *404* ]]; then
  echo "STALL_DETECTED — running incident capture + wire sniff (no signalk restart)" | tee -a "$OUT"
  /home/pi/capture-wind-incident.sh 2>&1 | tee -a "/home/pi/wind-health/incidents/${TS}-incident.txt"
  /home/pi/wire-sniff-wind.sh 2>&1 | tee -a "/home/pi/wind-health/incidents/${TS}-wire-sniff-run.txt"
  echo "STALL bundle complete. SignalK restarted by wire-sniff script." | tee -a "$OUT"
  exit 2
fi

echo "HEALTHY (delta=$DELTA)" | tee -a "$OUT"
exit 0
