#!/bin/bash
# Enable SignalK debug logging for wind ingest RCA.
# Writes ~/.signalk/debug (read at server start). See docs/wind_post_boot_ingest_stall.md

set -euo pipefail
DEBUG_FILE="${HOME}/.signalk/debug"
KEYS="signalk:streams:serialport,signalk:streams:nmea0183-signalk,signalk:streams:logging"

if [[ -f "$DEBUG_FILE" ]]; then
  cp -a "$DEBUG_FILE" "${DEBUG_FILE}.bak-$(date +%Y%m%d-%H%M%S)"
fi

echo "$KEYS" > "$DEBUG_FILE"
chmod 600 "$DEBUG_FILE"

echo "Wrote $DEBUG_FILE:"
cat "$DEBUG_FILE"
echo
echo "Restart SignalK to apply: sudo systemctl restart signalk.service"
echo "Debug output goes to journal: journalctl -u signalk -f"
