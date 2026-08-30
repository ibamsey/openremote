#!/usr/bin/env python3
"""
RED test: OpenCPN starts with serial wind BEFORE SignalK (Aug 20 boot order).

1. Stop SignalK
2. Inject OpenCPN serial + start OpenCPN (should grab ttyAMA4)
3. Start SignalK (expect Cannot lock port / zero MWV)
4. Restore OpenCPN config, kill OpenCPN, restart SignalK
"""
import glob
import json
import os
import subprocess
import sys
import time
import urllib.request

TODAY = time.strftime("%Y-%m-%d")


def mwv_count():
    n = 0
    for path in glob.glob(f"/home/pi/.signalk/skserver-raw_{TODAY}*.log"):
        with open(path, "rb") as f:
            n += f.read().count(b"WIMWV")
    return n


def lsof_port():
    return subprocess.run(["lsof", "/dev/ttyAMA4"], capture_output=True, text=True).stdout.strip()


def api_wind():
    try:
        d = json.loads(
            urllib.request.urlopen(
                "http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent",
                timeout=5,
            ).read()
        )
        return d.get("value"), d.get("timestamp")
    except Exception as exc:
        return None, str(exc)


def start_opencpn():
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
    time.sleep(12)
    return subprocess.run(["pgrep", "-x", "opencpn"], capture_output=True, text=True).stdout.strip()


def cleanup():
    subprocess.run(["pkill", "-x", "opencpn"], check=False)
    time.sleep(2)
    subprocess.run(["python3", "/home/pi/inject-opencpn-wind-serial.py", "restore"], check=False)
    subprocess.run(["sudo", "systemctl", "restart", "signalk.service"], check=False)
    time.sleep(15)


def main():
    print("=== OpenCPN-first boot order RED test (Aug 20) ===")
    try:
        subprocess.run(["sudo", "systemctl", "stop", "signalk.service"], check=True)
        time.sleep(2)

        subprocess.run(["python3", "/home/pi/inject-opencpn-wind-serial.py", "inject"], check=True)
        pid = start_opencpn()
        print(f"opencpn pid={pid or 'FAILED'}")
        print("--- lsof after OpenCPN start (SignalK stopped) ---")
        print(lsof_port())

        opencpn_has_port = "opencpn" in lsof_port().lower()
        print(f"opencpn holds ttyAMA4: {opencpn_has_port}")

        print("--- start SignalK while OpenCPN may hold port ---")
        subprocess.run(["sudo", "systemctl", "start", "signalk.service"], check=False)
        time.sleep(12)

        journal = subprocess.run(
            ["journalctl", "-u", "signalk.service", "-n", "30", "--no-pager"],
            capture_output=True,
            text=True,
        ).stdout
        lock_fail = "Cannot lock port" in journal
        print("--- lsof with both running ---")
        print(lsof_port())
        print(f"Cannot lock port: {lock_fail}")

        c0 = mwv_count()
        time.sleep(10)
        c1 = mwv_count()
        val, ts = api_wind()
        print(f"MWV delta_10s={c1 - c0} api={val} ts={ts}")

        reproduced = lock_fail or (c1 - c0) < 20 or not opencpn_has_port
        if lock_fail or (opencpn_has_port and (c1 - c0) < 20):
            print("RED PASS: OpenCPN blocked or starved SignalK wind ingest")
            return 0
        print("RED FAIL: could not reproduce Aug 20 port contention")
        return 1
    finally:
        print("--- cleanup ---")
        cleanup()


if __name__ == "__main__":
    sys.exit(main())
