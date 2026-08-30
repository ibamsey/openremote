#!/usr/bin/env python3
"""Start OpenCPN with wind serial + SignalK; measure MWV starvation (RED test)."""
import glob
import json
import os
import subprocess
import sys
import time
import urllib.request

TODAY = time.strftime("%Y-%m-%d")


def mwv_count():
    total = 0
    for path in glob.glob(f"/home/pi/.signalk/skserver-raw_{TODAY}*.log"):
        with open(path, "rb") as f:
            total += f.read().count(b"WIMWV")
    return total


def api_wind():
    try:
        url = "http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent"
        d = json.loads(urllib.request.urlopen(url, timeout=5).read())
        return d.get("value"), d.get("timestamp")
    except Exception as exc:
        return None, str(exc)


def lsof_ttyama4():
    r = subprocess.run(["lsof", "/dev/ttyAMA4"], capture_output=True, text=True)
    return r.stdout.strip()


def restart_opencpn():
    subprocess.run(["pkill", "-x", "opencpn"], check=False)
    time.sleep(2)
    env = os.environ.copy()
    env["DISPLAY"] = os.environ.get("DISPLAY", ":0")
    subprocess.Popen(
        ["opencpn"],
        env=env,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        start_new_session=True,
    )
    time.sleep(10)
    r = subprocess.run(["pgrep", "-x", "opencpn"], capture_output=True, text=True)
    return bool(r.stdout.strip())


def main():
    print("=== OpenCPN + SignalK contention RED test ===")

    print("--- baseline (SignalK only, OpenCPN SignalK-only or stopped) ---")
    b0 = mwv_count()
    time.sleep(10)
    b1 = mwv_count()
    print(f"baseline MWV delta_10s={b1 - b0}")
    print(lsof_ttyama4())

    print("--- inject OpenCPN serial on ttyOP_4 and restart OpenCPN ---")
    subprocess.run(["python3", "/home/pi/inject-opencpn-wind-serial.py", "inject"], check=True)
    if not restart_opencpn():
        print("FAIL could not start opencpn")
        subprocess.run(["python3", "/home/pi/inject-opencpn-wind-serial.py", "restore"], check=False)
        return 1

    print("OpenCPN running with SignalK + serial wind")
    print(lsof_ttyama4())

    c0 = mwv_count()
    v0, t0 = api_wind()
    time.sleep(10)
    c1 = mwv_count()
    v1, t1 = api_wind()
    delta = c1 - c0
    print(f"contention MWV delta_10s={delta} (baseline was {b1 - b0})")
    print(f"api before={v0} after={v1}")

    owners = lsof_ttyama4()
    multi = sum(1 for line in owners.splitlines()[1:] if line.strip())
    print("--- cleanup ---")
    subprocess.run(["pkill", "-x", "opencpn"], check=False)
    time.sleep(2)
    subprocess.run(["python3", "/home/pi/inject-opencpn-wind-serial.py", "restore"], check=False)

    reproduced = delta < (b1 - b0) * 0.5 or multi > 1
    if reproduced:
        print("RED PASS: OpenCPN serial contention affected wind ingest")
        return 0
    print("RED inconclusive: MWV did not drop sharply (check lsof / manual OpenCPN debug window)")
    return 1


if __name__ == "__main__":
    sys.exit(main())
