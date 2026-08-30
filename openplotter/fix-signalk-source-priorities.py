#!/usr/bin/env python3
"""Remove navigation.headingTrue from SignalK sourcePriorities.

GPS/AIS serial providers on this boat do not publish headingTrue. Leaving
gps-ais priority (timeout 0) blocks Derived Data from supplying
navigation.headingTrue, which groundWind needs for TWD/TWS.

Safe to run: only edits sourcePriorities in settings.json.
"""

from __future__ import annotations

import json
import shutil
import sys
from datetime import datetime
from pathlib import Path

SETTINGS = Path("/home/pi/.signalk/settings.json")


def main() -> int:
    if not SETTINGS.exists():
        print(f"FAIL {SETTINGS} not found")
        return 1

    data = json.loads(SETTINGS.read_text())
    sp = data.get("sourcePriorities", {})
    key = "navigation.headingTrue"
    if key not in sp:
        print(f"OK {key} not in sourcePriorities (nothing to do)")
        return 0

    backup = SETTINGS.with_suffix(f".json.bak-{datetime.now().strftime('%Y%m%d-%H%M%S')}")
    shutil.copy2(SETTINGS, backup)
    del sp[key]
    data["sourcePriorities"] = sp
    SETTINGS.write_text(json.dumps(data, indent=2) + "\n")
    print(f"Removed {key} from sourcePriorities")
    print(f"Backup: {backup}")
    print("Restart SignalK: sudo systemctl restart signalk.service")
    return 0


if __name__ == "__main__":
    sys.exit(main())
