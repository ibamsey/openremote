#!/usr/bin/env python3
"""Sniff all ttyAMA/ttyOP ports @ 4800 while ESP32 pin-scan runs."""
import glob
import os
import select
import subprocess
import sys
import termios
import time

SECONDS = int(os.environ.get("SNIFF_SECONDS", "22"))


def open_port(dev):
    fd = os.open(dev, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    attrs = termios.tcgetattr(fd)
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[4] = termios.B4800
    attrs[5] = termios.B4800
    attrs[6][termios.VMIN] = 0
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)
    return fd


def main():
    devices = sorted(set(glob.glob("/dev/ttyAMA*") + glob.glob("/dev/ttyOP_*")))
    print(f"=== stop signalk, scan {len(devices)} ports for {SECONDS}s ===")
    print("devices:", " ".join(devices))
    subprocess.run(["sudo", "systemctl", "stop", "signalk.socket", "signalk.service"], check=True)
    time.sleep(1)

    states = {}
    try:
        for dev in devices:
            try:
                fd = open_port(dev)
                states[dev] = {"fd": fd, "buf": b"", "bytes": 0, "lines": [], "mwv": 0}
            except OSError as exc:
                print(f"skip {dev}: {exc}")

        end = time.time() + SECONDS
        while time.time() < end and states:
            rlist, _, _ = select.select([s["fd"] for s in states.values()], [], [], 0.2)
            for dev, st in states.items():
                if st["fd"] not in rlist:
                    continue
                try:
                    chunk = os.read(st["fd"], 4096)
                except BlockingIOError:
                    continue
                if not chunk:
                    continue
                st["bytes"] += len(chunk)
                st["buf"] += chunk
                while b"\r" in st["buf"] or b"\n" in st["buf"]:
                    for sep in (b"\r", b"\n"):
                        if sep in st["buf"]:
                            line, _, st["buf"] = st["buf"].partition(sep)
                            break
                    text = line.decode("ascii", "replace").strip()
                    if not text:
                        continue
                    st["lines"].append(text)
                    if "MWV" in text:
                        st["mwv"] += 1
    finally:
        print("=== start signalk ===")
        subprocess.run(["sudo", "systemctl", "start", "signalk.service"], check=False)
        for st in states.values():
            os.close(st["fd"])

    any_data = False
    for dev in sorted(states):
        st = states[dev]
        sample = st["lines"][0][:80] if st["lines"] else ""
        print(f"{dev}: bytes={st['bytes']} lines={len(st['lines'])} mwv={st['mwv']} sample={sample!r}")
        if st["bytes"] > 0:
            any_data = True
            for line in st["lines"][:5]:
                if "123,R,45.6" in line or "MWV" in line:
                    print(f"  -> {line}")

    if not any_data:
        print("FAIL: no bytes on any serial port")
        sys.exit(1)
    sys.exit(0)


if __name__ == "__main__":
    main()
