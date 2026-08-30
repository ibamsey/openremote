#!/usr/bin/env python3
"""Quick wind feed check for NASA emulator on ttyOP_4."""
import glob
import json
import os
import re
import subprocess
import time
import urllib.request

print("=== ttyAMA4 owner ===")
r = subprocess.run(["lsof", "/dev/ttyAMA4"], capture_output=True, text=True)
out = r.stdout.strip() or r.stderr.strip() or "not open"
print(out)
owner_count = len([l for l in out.splitlines() if l.strip() and not l.startswith("COMMAND")])
if owner_count > 1:
    print(f"WARN serial contention: {owner_count} processes on ttyAMA4")

today = time.strftime("%Y-%m-%d")
logs = glob.glob("/home/pi/.signalk/skserver-raw_*.log")
today_logs = [p for p in logs if f"skserver-raw_{today}" in os.path.basename(p)]
if today_logs:
    log = max(today_logs, key=os.path.getmtime)
else:
    # Avoid stale 2080-dated files when RTC was wrong; prefer newest real-date log
    real = [p for p in logs if re.search(r"skserver-raw_20(2[0-9]|1[6-9])", os.path.basename(p))]
    log = max(real or logs, key=os.path.getmtime) if logs else None

print(f"log={log}")
if log:
    with open(log, "rb") as f:
        before = f.read().count(b"WIMWV")
    time.sleep(10)
    with open(log, "rb") as f:
        after = f.read().count(b"WIMWV")
    print(f"MWV before={before} after={after} delta_10s={after - before}")
    with open(log, "rb") as f:
        lines = [l for l in f.readlines() if b"WIMWV" in l][-5:]
    print("=== last MWV lines ===")
    for l in lines:
        s = l.decode("ascii", "replace").strip()
        if ";N;" in s:
            s = s.split(";N;", 1)[1]
        print(s[:80])

print("=== API ===")
for path in ("speedApparent", "angleApparent"):
    try:
        url = f"http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/{path}"
        d = json.loads(urllib.request.urlopen(url, timeout=5).read().decode())
        print(f"{path}: value={d.get('value')} source={d.get('$source')}")
    except Exception as e:
        print(f"{path}: ERROR {e}")
