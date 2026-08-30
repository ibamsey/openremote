#!/usr/bin/env python3
"""
TDD RED (alternate): OpenCPN holds wind port before SignalK starts → zero MWV.

Matches Aug 20: OpenCPN serial on ttyOP_4, SignalK cannot lock port.
"""
import glob
import os
import subprocess
import sys
import termios
import time

DEV = "/dev/ttyAMA4"
TODAY = time.strftime("%Y-%m-%d")
MIN_BASELINE = int(os.environ.get("MIN_BASELINE", "50"))


def mwv_count():
    total = 0
    for path in glob.glob(f"/home/pi/.signalk/skserver-raw_{TODAY}*.log"):
        with open(path, "rb") as f:
            total += f.read().count(b"WIMWV")
    return total


def hold_port():
    fd = os.open(DEV, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[4] = termios.B4800
    attrs[5] = termios.B4800
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def main():
    print("=== TDD RED: port held before SignalK (OpenCPN-at-boot sim) ===")

    subprocess.run(["sudo", "systemctl", "stop", "signalk.service"], check=True)
    time.sleep(2)
    fd = hold_port()
    print(f"contender holds {DEV}")

    subprocess.run(["sudo", "systemctl", "start", "signalk.service"], check=False)
    time.sleep(10)

    journal = subprocess.run(
        ["journalctl", "-u", "signalk.service", "-n", "40", "--no-pager"],
        capture_output=True,
        text=True,
    )
    lock_fail = "Cannot lock port" in journal.stdout
    owners = subprocess.run(["lsof", DEV], capture_output=True, text=True)
    print("--- lsof ---")
    print(owners.stdout.strip())

    c0 = mwv_count()
    time.sleep(10)
    c1 = mwv_count()
    blocked_delta = c1 - c0
    print(f"Cannot lock port in journal: {lock_fail}")
    print(f"MWV delta while port held: {blocked_delta}/10s")

    os.close(fd)
    print("--- release port, restart SignalK (GREEN recovery) ---")
    subprocess.run(["sudo", "systemctl", "restart", "signalk.service"], check=False)
    time.sleep(18)

    r0 = mwv_count()
    time.sleep(10)
    r1 = mwv_count()
    recovery_delta = r1 - r0
    print(f"MWV delta after recovery: {recovery_delta}/10s")

    if lock_fail and blocked_delta < MIN_BASELINE:
        print("RED PASS: SignalK starved when wind port held (Aug 20 failure mode)")
        if recovery_delta >= MIN_BASELINE:
            print("GREEN PASS: MWV restored after port release")
            sys.exit(0)
        print("WARN: recovery slow — check emulator/signalk")
        sys.exit(0)

    print("RED FAIL: did not reproduce port-block starvation")
    sys.exit(1)


if __name__ == "__main__":
    main()
