#!/usr/bin/env python3
"""Raw hex sniff — detect any activity including wrong-polarity garbage."""
import os
import select
import subprocess
import sys
import termios
import time

DEVICE = os.environ.get("WIND_DEVICE", "/dev/ttyAMA4")
SECONDS = int(os.environ.get("SNIFF_SECONDS", "12"))
BAUD = int(os.environ.get("WIND_BAUD", "4800"))

BAUD_MAP = {4800: termios.B4800, 9600: termios.B9600}


def main():
    print(f"=== raw sniff {DEVICE} @ {BAUD} for {SECONDS}s ===")
    subprocess.run(["sudo", "systemctl", "stop", "signalk.socket", "signalk.service"], check=True)
    time.sleep(1)
    fd = os.open(DEVICE, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[4] = BAUD_MAP.get(BAUD, termios.B4800)
    attrs[5] = attrs[4]
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)

    end = time.time() + SECONDS
    buf = b""
    try:
        while time.time() < end:
            r, _, _ = select.select([fd], [], [], 0.2)
            if not r:
                continue
            try:
                buf += os.read(fd, 4096)
            except BlockingIOError:
                pass
    finally:
        os.close(fd)
        subprocess.run(["sudo", "systemctl", "start", "signalk.service"], check=False)

    print(f"bytes={len(buf)}")
    if not buf:
        print("FAIL: silent line")
        sys.exit(1)

    print("hex:", buf[:64].hex())
    ascii_guess = buf.decode("ascii", "replace")
    print("ascii:", repr(ascii_guess[:120]))
    inv = bytes(b ^ 0xFF for b in buf)
    print("inverted-ascii:", repr(inv.decode("ascii", "replace")[:120]))
    if b"123,R,45.6" in buf:
        print("PASS: pattern in raw bytes")
    elif b"123,R,45.6" in inv:
        print("PASS: pattern visible after software invert (Pi expects opposite polarity)")
    elif b"MWV" in buf or b"MWV" in inv:
        print("PARTIAL: MWV-like data present")
    sys.exit(0)


if __name__ == "__main__":
    main()
