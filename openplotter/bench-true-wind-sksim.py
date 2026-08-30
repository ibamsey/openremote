#!/usr/bin/env python3
"""
Bench test: true wind via sksim + NASA emulator (optional, restores settings).

Temporarily disables real GPS serial providers so sksim SOG/heading/position
win. Wind apparent stays from the wind provider (emulator/NASA on ttyOP_4).

**Prerequisite:** Start sksim from SignalK Admin → Webapps → SKsim → **Start**
before running this script (sksim does not auto-transmit until started).

Usage on Pi (emulator running, sksim started):

  sudo python3 /home/pi/bench-true-wind-sksim.py
  sudo python3 /home/pi/bench-true-wind-sksim.py --dry-run

Backs up settings.json, restores after test.
"""

from __future__ import annotations

import argparse
import json
import shutil
import subprocess
import sys
import time
import urllib.request
from datetime import datetime
from pathlib import Path

SETTINGS = Path("/home/pi/.signalk/settings.json")
API = "http://localhost:3000/signalk/v1/api/vessels/self"


def api(path: str) -> dict | None:
    try:
        with urllib.request.urlopen(f"{API}/{path}", timeout=8) as r:
            return json.loads(r.read().decode())
    except Exception:
        return None


def restart_signalk() -> None:
    subprocess.run(["sudo", "systemctl", "restart", "signalk.service"], check=True)
    for _ in range(30):
        time.sleep(2)
        if api("environment/wind/speedApparent"):
            return
    raise RuntimeError("SignalK API not ready after restart")


def disable_gps_providers(data: dict) -> None:
    for p in data.get("pipedProviders", []):
        if p.get("id") in ("gps", "gps-ais"):
            p["enabled"] = False


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--dry-run", action="store_true")
    args = parser.parse_args()

    data = json.loads(SETTINGS.read_text())
    sksim_cfg = Path("/home/pi/.signalk/plugin-config-data/sksim.json")
    if sksim_cfg.exists():
        sk = json.loads(sksim_cfg.read_text())
        if not sk.get("enabled"):
            print("WARN sksim plugin disabled — enable in SignalK admin first")
    else:
        print("WARN sksim.json missing")

    backup = SETTINGS.with_suffix(f".json.bench-{datetime.now().strftime('%Y%m%d-%H%M%S')}")
    if not args.dry_run:
        shutil.copy2(SETTINGS, backup)
        print(f"Backup: {backup}")

    patched = json.loads(json.dumps(data))
    disable_gps_providers(patched)

    if args.dry_run:
        print("DRY RUN would disable gps + gps-ais providers and restart SignalK")
        return 0

    SETTINGS.write_text(json.dumps(patched, indent=2) + "\n")
    print("Disabled gps/gps-ais providers for bench test")
    restart_signalk()
    time.sleep(5)

    checks = {
        "AWA": "environment/wind/angleApparent",
        "AWS": "environment/wind/speedApparent",
        "SOG": "navigation/speedOverGround",
        "HDG": "navigation/headingTrue",
        "TWD": "environment/wind/directionTrue",
        "TWS": "environment/wind/speedOverGround",
    }
    fail = 0
    print("\n=== Bench results ===")
    for name, path in checks.items():
        d = api(path)
        if not d or d.get("value") is None:
            print(f"  FAIL {name} {path}")
            fail += 1
        else:
            print(f"  OK   {name} value={d.get('value')} source={d.get('$source')}")

    SETTINGS.write_text(json.dumps(data, indent=2) + "\n")
    print("\nRestored original settings.json")
    restart_signalk()
    print("Restored gps providers and restarted SignalK")

    if fail:
        print(f"\nFAIL bench-true-wind ({fail} paths missing)")
        return 1
    print("\nPASS bench-true-wind-sksim")
    return 0


if __name__ == "__main__":
    sys.exit(main())
