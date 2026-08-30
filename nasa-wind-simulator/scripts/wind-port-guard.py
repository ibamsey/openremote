#!/usr/bin/env python3
"""Ensure single SignalK owner of wind serial port; kill stale node holders."""
import subprocess
import sys

DEV = "/dev/ttyAMA4"


def main():
    r = subprocess.run(["lsof", DEV], capture_output=True, text=True)
    lines = [l for l in r.stdout.splitlines()[1:] if l.strip()]
    if not lines:
        print(f"OK {DEV} not open")
        return 0

    pids = []
    for line in lines:
        parts = line.split()
        if len(parts) >= 2:
            pids.append(int(parts[1]))

    signalk = subprocess.run(
        ["pgrep", "-f", "signalk-server"],
        capture_output=True,
        text=True,
    )
    sk_pids = {int(x) for x in signalk.stdout.split() if x.strip()}

    stale = [p for p in pids if p not in sk_pids]
    if stale:
        print(f"WARN stale holders of {DEV}: {stale}")
        for pid in stale:
            subprocess.run(["sudo", "kill", str(pid)], check=False)
        print("Killed stale processes — restart signalk if needed")
        return 1

    if len(pids) > 1:
        print(f"FAIL multiple owners: {lines}")
        return 1

    print(f"OK single owner PID {pids[0]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
