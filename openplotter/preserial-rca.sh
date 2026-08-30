#!/bin/bash
# Experiment B: log termios before/after forced stty; invoked by SignalK PRESERIALCOMMAND.
# Usage: preserial-rca.sh <device>   (device passed by signalk-server)

set -euo pipefail
DEV="${1:?device arg required}"
TS=$(date +%s.%N)
LOG=/home/pi/wind-health/boot-timeline/preserial.log
mkdir -p /home/pi/wind-health/boot-timeline

# Resolve symlinks for logging (ttyOP_4 -> ttyAMA4)
REAL=$(readlink -f "$DEV" 2>/dev/null || echo "$DEV")

{
  echo "=== preserial $TS uptime=$(awk '{print $1}' /proc/uptime) dev=$DEV real=$REAL ==="
  echo "--- stty BEFORE ---"
  stty -F "$DEV" -a 2>&1 || echo "stty-before-failed"
  sudo python3 - <<PYEOF 2>/dev/null || true
import fcntl, struct, sys
dev = "$REAL"
TIOCGICOUNT = 0x545D
try:
    with open(dev, 'rb', buffering=0) as f:
        buf = bytearray(4 * 11)
        fcntl.ioctl(f, TIOCGICOUNT, buf)
        v = struct.unpack('11i', buf)
        print(f"icount rx={v[4]} frame={v[6]} brk={v[9]}")
except Exception as e:
    print(f"icount-err: {e}")
PYEOF
  echo "--- applying stty 4800 raw -echo ---"
  stty -F "$DEV" 4800 raw -echo 2>&1 || echo "stty-apply-failed"
  echo "--- stty AFTER ---"
  stty -F "$DEV" -a 2>&1 || echo "stty-after-failed"
} >> "$LOG"

exit 0
