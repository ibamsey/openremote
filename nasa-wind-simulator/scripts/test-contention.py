#!/usr/bin/env python3
"""
TDD RED test: reproduce Aug 2026 wind failure via serial port contention.

Baseline: SignalK + emulator → healthy MWV rate.
Fault: second process opens /dev/ttyAMA4 (simulates OpenCPN serial on wind port).
Expect: MWV rate drops and/or API stales (intermittent wind symptom).

Usage on Pi (emulator TX active, SignalK running):
  python3 test-contention.py
"""
import json
import os
import subprocess
import sys
import termios
import time
import urllib.request

DEV = os.environ.get("WIND_DEV", "/dev/ttyAMA4")
API = "http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent"
TODAY = time.strftime("%Y-%m-%d")
LOG_GLOB = f"/home/pi/.signalk/skserver-raw_{TODAY}"
MIN_BASELINE = int(os.environ.get("MIN_BASELINE", "50"))


def mwv_count():
    total = 0
    import glob

    for path in glob.glob(f"{LOG_GLOB}*.log"):
        try:
            with open(path, "rb") as f:
                total += f.read().count(b"WIMWV")
        except OSError:
            pass
    return total


def api_wind():
    try:
        d = json.loads(urllib.request.urlopen(API, timeout=5).read())
        return d.get("value"), d.get("$source"), d.get("timestamp")
    except Exception as exc:
        return None, None, str(exc)


def open_contender():
    """Hold wind port open like OpenCPN serial would (blocks or steals reads)."""
    fd = os.open(DEV, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[4] = termios.B4800
    attrs[5] = termios.B4800
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def main():
    print("=== TDD contention test (Aug 2026 failure mode) ===")
    print("Prereq: nasa-wind-emulator TX active, signalk.service running")

    owners = subprocess.run(["lsof", DEV], capture_output=True, text=True)
    print("--- baseline port owner ---")
    print(owners.stdout.strip() or "none")

    b0 = mwv_count()
    v0, s0, t0 = api_wind()
    time.sleep(10)
    b1 = mwv_count()
    baseline_delta = b1 - b0
    print(f"baseline delta_10s={baseline_delta} api_value={v0} source={s0}")

    if baseline_delta < MIN_BASELINE:
        print(f"SKIP baseline unhealthy (<{MIN_BASELINE} MWV/10s) — fix emulator/signalk first")
        sys.exit(2)

    print("--- fault inject: second reader on wind port (OpenCPN serial sim) ---")
    try:
        fd = open_contender()
    except OSError as exc:
        print(f"FAULT BLOCKED: cannot open {DEV} — {exc}")
        print("Note: Linux may hold exclusive lock while SignalK is open.")
        print("On the boat, OpenCPN blocked SignalK at startup (zero MWV), not shared read.")
        # Alternative RED: stop signalk briefly, verify second opener blocks re-acquire
        print("--- alternate RED: simulate OpenCPN holding port before SignalK ---")
        subprocess.run(["sudo", "systemctl", "stop", "signalk.service"], check=True)
        time.sleep(1)
        fd = open_contender()
        print(f"contender holds {DEV} (like OpenCPN at boot)")
        r = subprocess.run(
            ["sudo", "systemctl", "start", "signalk.service"],
            capture_output=True,
            text=True,
        )
        time.sleep(8)
        journal = subprocess.run(
            ["journalctl", "-u", "signalk.service", "-n", "30", "--no-pager"],
            capture_output=True,
            text=True,
        )
        lock_fail = "Cannot lock port" in journal.stdout
        c0 = mwv_count()
        time.sleep(10)
        c1 = mwv_count()
        os.close(fd)
        time.sleep(2)
        subprocess.run(["sudo", "systemctl", "restart", "signalk.service"], check=False)
        time.sleep(15)
        r0 = mwv_count()
        time.sleep(10)
        r1 = mwv_count()
        print(f"signalk lock error while contender open: {lock_fail}")
        print(f"MWV while blocked delta_10s={c1 - c0}")
        print(f"MWV after release+restart delta_10s={r1 - r0}")
        if lock_fail or (c1 - c0) < MIN_BASELINE:
            print("RED PASS: port held by second process starves SignalK wind ingest")
            sys.exit(0)
        print("RED FAIL: could not reproduce starvation via port hold")
        sys.exit(1)
    try:
        c0 = mwv_count()
        v1, s1, t1 = api_wind()
        time.sleep(10)
        c1 = mwv_count()
        contention_delta = c1 - c0
        v2, s2, t2 = api_wind()
        owners2 = subprocess.run(["lsof", DEV], capture_output=True, text=True)
        print(owners2.stdout.strip())
        print(f"contention delta_10s={contention_delta} api_before={v1} api_after={v2}")
    finally:
        os.close(fd)

    time.sleep(5)
    r0 = mwv_count()
    time.sleep(10)
    r1 = mwv_count()
    recovery_delta = r1 - r0
    v3, s3, t3 = api_wind()
    print(f"recovery delta_10s={recovery_delta} api_value={v3} source={s3}")

    reproduced = contention_delta < baseline_delta * 0.5
    if reproduced:
        print("RED PASS: contention reproduced MWV starvation (intermittent-wind symptom)")
        sys.exit(0)
    print("RED FAIL: contention did not reduce MWV rate — Linux exclusivity may block second reader")
    print(f"  baseline={baseline_delta}/10s contention={contention_delta}/10s recovery={recovery_delta}/10s")
    sys.exit(1)


if __name__ == "__main__":
    main()
