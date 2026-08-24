#!/usr/bin/env python3
"""Work around signalk-speed-wind-averaging reading avgWindDeltaPath from wrong level."""

import json
from pathlib import Path

p = Path("/home/pi/.signalk/plugin-config-data/signalk-speed-wind-averaging.json")
data = json.loads(p.read_text())
cfg = data.setdefault("configuration", {})
if "avgWindDeltaPath" not in cfg:
    cfg["avgWindDeltaPath"] = cfg.get("windDeltas", {}).get(
        "avgWindDeltaPath", "environment.wind.speedAverage"
    )
data["enableDebug"] = False
p.write_text(json.dumps(data, indent=2) + "\n")
print("Updated", p)
