#!/usr/bin/env bash
# Fix SignalK signalk-raspberry-pi-bme280 plugin on OpenPlotter.
#
# Two common failures:
#   1. i2c-bus native module built for old Node → rebuild after Node upgrade
#   2. Wrong I2C address (0x77 vs 0x76) → EIO at init; scan with: sudo i2cdetect -y 1
#
# OpenPlotter I2C (openplotter-i2c-read) may also publish BMP280 data; this script
# fixes the SignalK Node plugin path (inside.salon).
set -euo pipefail

CONF="${HOME}/.signalk/plugin-config-data/signalk-raspberry-pi-bme280.json"
SK="${HOME}/.signalk"

if [[ ! -f "$CONF" ]]; then
  echo "Missing $CONF — install signalk-raspberry-pi-bme280 in SignalK Admin first." >&2
  exit 1
fi

echo "Rebuilding i2c-bus for Node $(node --version)..."
(cd "$SK" && npm rebuild i2c-bus)

# This boat: BMP280/BME280 at 0x76 (verify with sudo i2cdetect -y 1)
python3 <<'PY'
import json
from pathlib import Path

p = Path("/home/pi/.signalk/plugin-config-data/signalk-raspberry-pi-bme280.json")
data = json.loads(p.read_text())
addr = data.get("configuration", {}).get("i2c_address", "")
if addr != "0x76":
    data.setdefault("configuration", {})["i2c_address"] = "0x76"
    p.write_text(json.dumps(data, indent=2) + "\n")
    print(f"Set i2c_address=0x76 (was {addr})")
else:
    print("i2c_address already 0x76")
PY

echo "Restarting signalk..."
sudo systemctl restart signalk
sleep 20
if journalctl -u signalk -b 0 --no-pager | grep -q "BME280 initialization succeeded"; then
  echo "OK: BME280 plugin initialized"
else
  echo "Check journal: journalctl -u signalk -b | grep -i bme280" >&2
  exit 1
fi
