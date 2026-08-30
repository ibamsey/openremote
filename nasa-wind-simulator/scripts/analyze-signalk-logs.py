#!/usr/bin/env python3
"""Summarize MWV rates and gaps in SignalK skserver-raw logs."""

from __future__ import annotations

import glob
import re
import sys
from datetime import datetime, timezone
from pathlib import Path

LOG_DIR = Path("/home/pi/.signalk")
MWV = re.compile(r"\$WIMWV|\$IIMWV|\$WMMWV|MWV,")


def analyze(path: Path) -> dict:
    lines = path.read_text(errors="replace").splitlines()
    mwv = 0
    garbled = 0
    timestamps: list[int] = []
    for line in lines:
        if MWV.search(line):
            mwv += 1
            if not line.strip().startswith("178") and ";N;$" not in line:
                garbled += 1
            elif ";N;" in line:
                ts = line.split(";", 1)[0]
                if ts.isdigit():
                    timestamps.append(int(ts))
            if ";N;$" not in line and MWV.search(line):
                garbled += 1
        elif line and not line[0].isdigit():
            garbled += 1

    max_gap_s = 0.0
    if len(timestamps) > 1:
        gaps = [(timestamps[i] - timestamps[i - 1]) / 1000 for i in range(1, len(timestamps))]
        max_gap_s = max(gaps) if gaps else 0.0

    start = end = None
    if timestamps:
        start = datetime.fromtimestamp(timestamps[0] / 1000, tz=timezone.utc)
        end = datetime.fromtimestamp(timestamps[-1] / 1000, tz=timezone.utc)

    return {
        "file": path.name,
        "lines": len(lines),
        "mwv": mwv,
        "garbled": garbled,
        "max_gap_s": max_gap_s,
        "start_utc": start.isoformat() if start else None,
        "end_utc": end.isoformat() if end else None,
    }


def main() -> None:
    if len(sys.argv) > 1:
        arg = sys.argv[1]
        files = sorted(glob.glob(arg)) if "*" in arg else [arg]
    else:
        files = sorted(LOG_DIR.glob("skserver-raw_2026-08-*.log"))
        files = [str(p) for p in files]
    if not files:
        print(f"No files match: {pattern}")
        return

    print(f"{'file':<35} {'mwv':>7} {'garbled':>8} {'max_gap_s':>10}  start/end UTC")
    print("-" * 90)
    for f in files:
        r = analyze(Path(f))
        span = ""
        if r["start_utc"]:
            span = f"{r['start_utc'][11:19]}–{r['end_utc'][11:19]}"
        print(
            f"{r['file']:<35} {r['mwv']:>7} {r['garbled']:>8} {r['max_gap_s']:>10.1f}  {span}"
        )


if __name__ == "__main__":
    main()
