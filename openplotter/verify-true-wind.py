#!/usr/bin/env python3
"""Verify apparent + true wind paths and Derived Data consistency on OpenPlotter."""

from __future__ import annotations

import json
import sys
import urllib.error
import urllib.request
from pathlib import Path

API = "http://localhost:3000/signalk/v1/api/vessels/self"
DERIVED = Path("/home/pi/.signalk/plugin-config-data/derived-data.json")
SWA = Path("/home/pi/.signalk/plugin-config-data/signalk-speed-wind-averaging.json")

PATHS = {
    "AWA": "environment/wind/angleApparent",
    "AWS": "environment/wind/speedApparent",
    "TWD": "environment/wind/directionTrue",
    "TWS_ground": "environment/wind/speedOverGround",
    "TWS_water": "environment/wind/speedTrue",
    "SOG": "navigation/speedOverGround",
    "HDG": "navigation/headingTrue",
    "HDM": "navigation/headingMagnetic",
    "POS": "navigation/position",
}


def get(path: str) -> dict | None:
    try:
        with urllib.request.urlopen(f"{API}/{path}", timeout=8) as r:
            return json.loads(r.read().decode())
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError):
        return None


def main() -> int:
    fail = 0
    print("=== Derived Data config ===")
    if DERIVED.exists():
        cfg = json.loads(DERIVED.read_text())
        w = cfg.get("configuration", {}).get("wind", {})
        h = cfg.get("configuration", {}).get("heading", {})
        gw = w.get("groundWind")
        hd = h.get("heading")
        print(f"  groundWind={gw}  heading={hd}  magneticVariation={h.get('magneticVariation')}")
        if not gw:
            print("  FAIL groundWind must be true for this boat")
            fail += 1
        if w.get("trueWind"):
            print("  WARN trueWind enabled (legacy no-op in plugin v1.44+)")
    else:
        print("  FAIL derived-data.json missing")
        fail += 1

    print("\n=== sourcePriorities ===")
    settings_path = Path("/home/pi/.signalk/settings.json")
    if settings_path.exists():
        sp = json.loads(settings_path.read_text()).get("sourcePriorities", {})
        if "navigation.headingTrue" in sp:
            print("  FAIL navigation.headingTrue pinned to GPS (blocks Derived Data)")
            print("       Run: python3 /home/pi/fix-signalk-source-priorities.py")
            fail += 1
        else:
            print("  OK navigation.headingTrue not pinned to GPS sources")

    print("\n=== speed-wind-averaging ===")
    if SWA.exists():
        swa = json.loads(SWA.read_text())
        wsp = swa.get("configuration", {}).get("windSpeedPath", "?")
        print(f"  windSpeedPath={wsp}")
        if wsp != "environment.wind.speedOverGround":
            print(
                "  WARN windSpeedPath should be environment.wind.speedOverGround "
                "(groundWind TWS), not speedTrue"
            )
            fail += 1
    else:
        print("  (plugin config not found — skip)")

    print("\n=== SignalK API paths ===")
    results: dict[str, dict | None] = {}
    for name, path in PATHS.items():
        d = get(path)
        results[name] = d
        if d is None:
            print(f"  {name:12} {path}: NO RESPONSE")
            continue
        val = d.get("value")
        src = d.get("$source", "?")
        if isinstance(val, float):
            print(f"  {name:12} {path}: value={val:.4g} source={src}")
        else:
            print(f"  {name:12} {path}: value={val} source={src}")

    print("\n=== Logical checks ===")
    awa, aws = results.get("AWA"), results.get("AWS")
    if awa and awa.get("value") is not None and aws and aws.get("value") is not None:
        if awa.get("$source", "").startswith("wind") or "wind" in str(awa.get("$source", "")):
            print("  OK apparent wind from wind provider")
        else:
            print(f"  WARN AWA source={awa.get('$source')}")
    else:
        print("  SKIP apparent wind (missing — instrument/emulator off?)")

    twd = results.get("TWD")
    tws_g = results.get("TWS_ground")
    sog = results.get("SOG")
    hdg = results.get("HDG")

    inputs_ok = all(
        x and x.get("value") is not None
        for x in (awa, aws, sog, hdg)
    )
    if not inputs_ok:
        print("  SKIP true wind (need AWA, AWS, SOG, headingTrue — enable GPS/sksim on bench)")
    elif twd and twd.get("value") is not None and tws_g and tws_g.get("value") is not None:
        if "derived" in str(twd.get("$source", "")):
            print("  OK TWD from derived-data")
        else:
            print(f"  WARN TWD source={twd.get('$source')}")
        if "derived" in str(tws_g.get("$source", "")):
            print("  OK TWS (speedOverGround wind) from derived-data")
        else:
            print(f"  WARN TWS source={tws_g.get('$source')}")
    else:
        print("  FAIL true wind null despite inputs present")
        fail += 1

    tws_w = results.get("TWS_water")
    if tws_w and tws_w.get("value") is not None:
        print("  NOTE speedTrue (water) has value — paddle-wheel path; groundWind boat uses speedOverGround")

    if fail:
        print("\nFAIL verify-true-wind")
        return 1
    print("\nPASS verify-true-wind (or SKIP where inputs unavailable)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
