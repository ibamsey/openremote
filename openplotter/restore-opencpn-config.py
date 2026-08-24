#!/usr/bin/env python3
"""Patch opencpn.conf for restore: o-charts enabled, SignalK only, no serial."""

from __future__ import annotations

import re
import sys
from pathlib import Path

CONF = Path("/home/pi/.opencpn/opencpn.conf")
SIGNALK_CONN = (
    "1;3;localhost;3000;0;;4800;1;0;0;;0;;3;0;0;0;1;SignalK;0"
)
BRITISH_ISLES_INFO = "British Isles 2025;2025/1-2;2026-04-22;Installed, Up-to-date."


def patch(content: str) -> str:
    content = re.sub(
        r"(?m)^DataConnections=.*$",
        f"DataConnections={SIGNALK_CONN}",
        content,
        count=1,
    )
    content = re.sub(
        r"(?m)^PriorityPosition=.*$",
        "PriorityPosition=",
        content,
        count=1,
    )
    content = re.sub(
        r"(?m)^PriorityVelocity=.*$",
        "PriorityVelocity=",
        content,
        count=1,
    )
    content = re.sub(
        r"(?m)^PrioritySatellites=.*$",
        "PrioritySatellites=",
        content,
        count=1,
    )

    ocharts_section = (
        "[PlugIns/libo-charts_pi.so]\n"
        "bEnabled=1\n"
        f"installedChartListData={BRITISH_ISLES_INFO}\n"
    )
    content = re.sub(
        r"\[PlugIns/libo-charts_pi\.so\]\nbEnabled=0\n",
        ocharts_section,
        content,
        count=1,
    )

    if "installedChartListData=" not in content:
        raise RuntimeError("Failed to patch o-charts plugin section")

    return content


def main() -> int:
    if not CONF.exists():
        print(f"Missing {CONF}", file=sys.stderr)
        return 1

    original = CONF.read_text(encoding="utf-8", errors="replace")
    updated = patch(original)
    if updated == original:
        print("No changes applied", file=sys.stderr)
        return 1

    CONF.write_text(updated, encoding="utf-8")
    print("Patched opencpn.conf:")
    print("  - SignalK localhost:3000 (serial removed)")
    print("  - o-charts plugin enabled")
    print("  - installedChartListData restored from Thu 20 log")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
