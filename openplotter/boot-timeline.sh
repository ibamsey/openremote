#!/bin/bash
# Experiment A: poll boot timeline for wind ingest RCA (read-only, no restarts).
# Installed as systemd oneshot @reboot; logs ~3 min of 1 Hz samples.

set -euo pipefail
OUTDIR=/home/pi/wind-health/boot-timeline
mkdir -p "$OUTDIR"
TS=$(date +%Y%m%d-%H%M%S)
OUT="$OUTDIR/${TS}-timeline.log"
WIND_DEV=/dev/ttyAMA4
DURATION="${BOOT_TIMELINE_SEC:-180}"

read_icount() {
  sudo python3 - <<'PYEOF' 2>/dev/null || echo "icount=err"
import fcntl, struct
TIOCGICOUNT = 0x545D
with open('/dev/ttyAMA4', 'rb', buffering=0) as f:
    buf = bytearray(4 * 11)
    fcntl.ioctl(f, TIOCGICOUNT, buf)
    v = struct.unpack('11i', buf)
    print(f"rx={v[4]} frame={v[6]} brk={v[9]}")
PYEOF
}

mwv_count() {
  local log
  log=$(ls /home/pi/.signalk/skserver-raw_$(date +%Y-%m-%d)T*.log 2>/dev/null | tail -1)
  if [[ -n "${log:-}" && -f "$log" ]]; then
    grep -c WIMWV "$log" 2>/dev/null || echo 0
  else
    echo 0
  fi
}

{
  echo "=== boot timeline start $TS duration=${DURATION}s ==="
  echo "kernel: $(uname -r)"
  echo "signalk unit: $(systemctl is-active signalk.service 2>/dev/null || echo unknown)"
  prev_frame=""
  prev_mwv=""
  for ((i=0; i<DURATION; i++)); do
    up=$(awk '{print $1}' /proc/uptime)
    sk=$(systemctl is-active signalk.service 2>/dev/null || echo unknown)
    lsof_line=$(lsof "$WIND_DEV" 2>/dev/null | tail -1 || echo "none")
    stty_line=$(stty -F "$WIND_DEV" speed 2>/dev/null | head -1 || echo "stty-err")
    ic=$(read_icount)
    mwv=$(mwv_count)
    frame=$(echo "$ic" | sed -n 's/.*frame=\([0-9]*\).*/\1/p')
    if [[ -n "$prev_frame" && -n "$frame" ]]; then
      fd=$((frame - prev_frame))
    else
      fd="?"
    fi
    if [[ -n "$prev_mwv" && "$mwv" =~ ^[0-9]+$ && "$prev_mwv" =~ ^[0-9]+$ ]]; then
      md=$((mwv - prev_mwv))
    else
      md="?"
    fi
    echo "t=${i}s up=${up} sk=${sk} stty=${stty_line} frame_d=${fd} mwv_d=${md} lsof=${lsof_line} ${ic}"
    prev_frame="$frame"
    prev_mwv="$mwv"
    sleep 1
  done
  echo "=== boot timeline end ==="
} >> "$OUT" 2>&1

# Quick summary line for trial scripts
LOG=$(ls /home/pi/.signalk/skserver-raw_$(date +%Y-%m-%d)T*.log 2>/dev/null | tail -1)
C1=$(grep -c WIMWV "$LOG" 2>/dev/null || echo 0)
sleep 10
C2=$(grep -c WIMWV "$LOG" 2>/dev/null || echo 0)
D=$((C2 - C1))
curl -sf http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent >/dev/null 2>&1 && API=OK || API=404
echo "TIMELINE_SUMMARY file=$OUT delta=$D api=$API" >> "$OUT"
