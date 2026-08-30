#!/usr/bin/env python3
"""Temporarily add ttyOP_4 serial connection to OpenCPN for contention RED test."""
from pathlib import Path
import re
import shutil
import sys
from datetime import datetime

CONF = Path("/home/pi/.opencpn/opencpn.conf")
BACKUP = Path("/home/pi/opencpn-backups/contention-test")
SIGNALK = "1;3;localhost;3000;0;;4800;1;0;0;;0;;3;0;0;0;1;SignalK;0;;1;0;"
SERIAL = "0;2;0.0.0.0;0;0;/dev/ttyOP_4;4800;1;0;0;;0;;1;0;0;0;1"


def inject(content: str) -> str:
    if "/dev/ttyOP_4" in content or "ttyOP_4" in content:
        raise RuntimeError("serial ttyOP_4 already in DataConnections")
    combined = f"{SIGNALK}|{SERIAL}"
    return re.sub(
        r"(?m)^DataConnections=.*$",
        f"DataConnections={combined}",
        content,
        count=1,
    )


def restore(content: str) -> str:
    return re.sub(
        r"(?m)^DataConnections=.*$",
        f"DataConnections={SIGNALK}",
        content,
        count=1,
    )


def main():
    action = sys.argv[1] if len(sys.argv) > 1 else "inject"
    if not CONF.exists():
        print(f"missing {CONF}", file=sys.stderr)
        return 1

    BACKUP.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    text = CONF.read_text(encoding="utf-8", errors="replace")

    if action == "inject":
        shutil.copy2(CONF, BACKUP / f"opencpn.conf.{stamp}")
        updated = inject(text)
        CONF.write_text(updated, encoding="utf-8")
        print("injected serial /dev/ttyOP_4 @ 4800 + SignalK")
        return 0

    if action == "restore":
        updated = restore(text)
        CONF.write_text(updated, encoding="utf-8")
        print("restored SignalK-only DataConnections")
        return 0

    print("usage: inject-opencpn-wind-serial.py inject|restore", file=sys.stderr)
    return 1


if __name__ == "__main__":
    raise SystemExit(main())
