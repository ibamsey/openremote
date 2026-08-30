#!/usr/bin/env python3
import glob
import json
import os

print("=== wind provider ===")
d = json.load(open("/home/pi/.signalk/settings.json"))
for p in d.get("pipedProviders", []):
    if p.get("id") == "wind":
        o = p["pipeElements"][0]["options"]["subOptions"]
        print("enabled:", p.get("enabled"))
        print("device:", o.get("device"))
        print("baud:", o.get("baudrate"))
        print("logging:", p["pipeElements"][0]["options"].get("logging"))

log = sorted(glob.glob("/home/pi/.signalk/skserver-raw_*.log"), key=os.path.getmtime, reverse=True)[0]
print("\n=== newest log ===", log)
with open(log, "rb") as f:
    lines = [l for l in f.readlines() if b"WIMWV" in l]
print("total MWV:", len(lines))
if lines:
    for l in lines[-3:]:
        print(l.decode("ascii", "replace").strip()[:100])
