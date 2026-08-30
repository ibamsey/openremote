#!/usr/bin/env python3
"""Sniff NASA wind serial on Pi (briefly stops SignalK)."""
import glob
import os
import subprocess
import sys
import termios
import time

DEVICE = os.environ.get("WIND_DEVICE", "/dev/ttyOP_4")
BAUD = int(os.environ.get("WIND_BAUD", "4800"))
SECONDS = int(os.environ.get("SNIFF_SECONDS", "25"))


def read_port(seconds):
    import select

    fd = os.open(DEVICE, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[0] = 0
    attrs[1] = 0
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0
    speed = termios.B9600 if BAUD == 9600 else termios.B4800
    attrs[4] = speed
    attrs[5] = speed
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)

    end = time.time() + seconds
    buf = b""
    lines = []
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.2)
        if not r:
            continue
        try:
            chunk = os.read(fd, 4096)
        except BlockingIOError:
            continue
        if not chunk:
            continue
        buf += chunk
        while b"\r" in buf or b"\n" in buf:
            for sep in (b"\r", b"\n"):
                if sep in buf:
                    line, _, buf = buf.partition(sep)
                    break
            text = line.decode("ascii", "replace").strip()
            if text:
                lines.append(text)
    os.close(fd)
    return lines


def main():
    print(f"=== stop signalk, sniff {DEVICE} @ {BAUD} for {SECONDS}s ===")
    subprocess.run(["sudo", "systemctl", "stop", "signalk.socket", "signalk.service"], check=True)
    try:
        time.sleep(1)
        lines = read_port(SECONDS)
    finally:
        print("=== start signalk ===")
        subprocess.run(["sudo", "systemctl", "start", "signalk.service"], check=False)

    mwv = [l for l in lines if "MWV" in l or "WIMWV" in l]
    print(f"total lines={len(lines)} mwv_lines={len(mwv)}")
    for l in mwv[:20]:
        print(l)
    if len(mwv) > 20:
        print(f"... +{len(mwv) - 20} more")

    expect_a = sum(1 for l in mwv if "123,R,45.6" in l)
    expect_b = sum(1 for l in mwv if "270,R,12.3" in l)
    print(f"pattern A (123/45.6): {expect_a}")
    print(f"pattern B (270/12.3): {expect_b}")

    if expect_a > 0 or expect_b > 0:
        print("PASS: test patterns seen on Pi serial input")
        sys.exit(0)
    if mwv:
        print("PARTIAL: MWV seen but not test patterns (emulator firmware?)")
        sys.exit(2)
    print("FAIL: no MWV on serial input")
    sys.exit(1)


if __name__ == "__main__":
    main()
