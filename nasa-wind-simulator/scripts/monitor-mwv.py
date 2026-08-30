#!/usr/bin/env python3
"""Count $WIMWV sentences on a serial port (emulator USB mirror @ 115200)."""

import argparse
import sys
import time

try:
    import serial
except ImportError:
    print("Install pyserial: pip install pyserial", file=sys.stderr)
    sys.exit(2)


def main():
    parser = argparse.ArgumentParser(description="Monitor MWV sentences on serial port")
    parser.add_argument("--port", default="COM4", help="Serial port (default COM4)")
    parser.add_argument("--baud", type=int, default=115200)
    parser.add_argument("--seconds", type=int, default=30)
    args = parser.parse_args()

    ser = serial.Serial(args.port, args.baud, timeout=1)
    deadline = time.time() + args.seconds
    mwv = 0
    print(f"Monitoring {args.port} @ {args.baud} for {args.seconds}s...")
    try:
        while time.time() < deadline:
            line = ser.readline().decode("ascii", "replace").strip()
            if "WIMWV" in line:
                mwv += 1
                if mwv <= 5:
                    print(line)
    finally:
        ser.close()

    rate = mwv / args.seconds
    print(f"MWV sentences: {mwv} in {args.seconds}s ({rate:.1f}/s)")
    if mwv < args.seconds * 5:
        print("WARN: rate below ~10/s - check emulator mirror/tx/scenario")
        sys.exit(1)
    print("OK")
    sys.exit(0)


if __name__ == "__main__":
    main()
