#!/bin/bash
# Post-reboot wind check for the ModemManager disable trial.
# Prints one summary line: HEALTHY/STALL + evidence. Never restarts SignalK.

TODAY=$(date +%Y-%m-%d)
LOG=$(ls /home/pi/.signalk/skserver-raw_${TODAY}T*.log 2>/dev/null | tail -1)
C1=$(grep -c WIMWV "$LOG" 2>/dev/null || echo 0)
sleep 10
C2=$(grep -c WIMWV "$LOG" 2>/dev/null || echo 0)
D=$((C2 - C1))
curl -sf http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent >/dev/null 2>&1 && API=OK || API=404
UP=$(awk '{print int($1)}' /proc/uptime)
MM=$(systemctl is-active ModemManager 2>/dev/null)
SK=$(systemctl is-active signalk.service 2>/dev/null)

read_icount() {
  sudo python3 - <<'PYEOF'
import fcntl, struct
TIOCGICOUNT = 0x545D
with open('/dev/ttyAMA4', 'rb', buffering=0) as f:
    buf = bytearray(4 * 11)
    fcntl.ioctl(f, TIOCGICOUNT, buf)
    v = struct.unpack('11i', buf)
    print(f"rx={v[4]} frame={v[6]} overrun={v[7]} brk={v[9]}")
PYEOF
}

IC=$(read_icount 2>/dev/null)

if [ "$D" -lt 50 ] || [ "$API" = "404" ]; then
  STTYA=$(sudo stty -F /dev/ttyAMA4 -a 2>/dev/null)
  SPEED=$(echo "$STTYA" | head -1)
  sleep 3
  IC2=$(read_icount 2>/dev/null)
  TS=$(date +%Y%m%d-%H%M%S)
  mkdir -p /home/pi/wind-health/incidents
  {
    echo "MM-trial STALL $TS uptime=${UP}s signalk=$SK mm=$MM"
    echo "MWV $C1 -> $C2 (delta $D) API=$API"
    echo "=== stty -a ==="
    echo "$STTYA"
    echo "=== icount t0: $IC"
    echo "=== icount t3: $IC2"
    echo "=== raw 2s read via fresh open (does reopen fix it?) ==="
    sudo timeout 2 cat /dev/ttyAMA4 | od -c | head -10
    echo "=== icount after raw read: $(read_icount 2>/dev/null)"
    lsof /dev/ttyAMA4 2>/dev/null
    journalctl -u signalk -b 0 --no-pager | grep signalk:streams | head -20
  } > /home/pi/wind-health/incidents/${TS}-mm-trial-stall.txt
  echo "STALL uptime=${UP}s delta=$D api=$API mm=$MM stty=[$SPEED] icount0=[$IC] icount3=[$IC2] bundle=${TS}-mm-trial-stall.txt"
else
  echo "HEALTHY uptime=${UP}s delta=$D api=$API mm=$MM icount=[$IC]"
fi
