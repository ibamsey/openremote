#!/usr/bin/env python3
"""Sniff one device at several baud rates (quick)."""
import os
import select
import subprocess
import sys
import termios
import time

DEVICE = os.environ.get("WIND_DEVICE", "/dev/ttyAMA5")
SECONDS = int(os.environ.get("SNIFF_SECONDS", "6"))
BAUDS = [4800, 9600, 38400, 115200]

BAUD_MAP = {
    4800: termios.B4800,
    9600: termios.B9600,
    38400: termios.B38400,
    115200: termios.B115200,
}


def sniff(baud):
    fd = os.open(DEVICE, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[4] = BAUD_MAP[baud]
    attrs[5] = BAUD_MAP[baud]
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)

    end = time.time() + SECONDS
    buf = b""
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.2)
        if not r:
            continue
        try:
            buf += os.read(fd, 4096)
        except BlockingIOError:
            pass
    os.close(fd)
    return buf


def main():
    print(f"=== {DEVICE} multi-baud sniff ({SECONDS}s each) ===")
    subprocess.run(["sudo", "systemctl", "stop", "signalk.socket", "signalk.service"], check=True)
    time.sleep(1)
    try:
        for baud in BAUDS:
            data = sniff(baud)
            ascii_preview = data[:120].decode("ascii", "replace")
            mwv = data.count(b"MWV") + data.count(b"WIMWV")
            print(f"@{baud}: bytes={len(data)} mwv_hits={mwv} preview={ascii_preview!r}")
            if b"123,R,45.6" in data:
                print("  *** MATCH pattern A ***")
    finally:
        subprocess.run(["sudo", "systemctl", "start", "signalk.service"], check=False)


if __name__ == "__main__":
    main()
