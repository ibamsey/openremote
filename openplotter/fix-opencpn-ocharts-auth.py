#!/usr/bin/env python3
"""Restore o-charts shop auth from OpenCPN logs + sane chart display settings.

Run on the Pi with OpenCPN STOPPED. If chartlist.dat is empty (42 bytes), this
also strips the directory fingerprint from ChartDir1 so the next GUI-triggered
scan (Options -> Charts -> Chart Files -> Scan Charts and Update Database -> OK)
actually rescans and picks up *.oesu charts. Do NOT delete chartlist.dat: a
missing database triggers OpenCPN's startup rebuild, which runs BEFORE plugins
load and produces an empty database that blocks oeSENC rendering.
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

CONF = Path("/home/pi/.opencpn/opencpn.conf")
LOGS = [Path("/home/pi/.opencpn/opencpn.log"), Path("/home/pi/.opencpn/opencpn.log.log")]
CHARTLIST = Path("/home/pi/.opencpn/chartlist.dat")
CHART_BASE = "/home/pi/Charts/oeuSENC-UK"
# Exact unquoted format from the last known-good config. Quoting this value
# breaks the plugin's chart-set parsing.
BRITISH_ISLES_INFO = "British Isles 2025;2025/1-2;2026-04-22;Installed, Up-to-date."

SHOP_RE = re.compile(
    r"username=([^&]+)&key=([0-9a-f]+).*?&systemName=([^&]+)&",
    re.IGNORECASE,
)


def load_shop_auth() -> tuple[str, str, str] | None:
    for log_path in LOGS:
        if not log_path.exists():
            continue
        text = log_path.read_text(encoding="utf-8", errors="replace")
        matches = SHOP_RE.findall(text)
        if matches:
            user, key, system = matches[-1]
            return user, key, system
    return None


def patch(content: str, user: str, key: str, system: str, strip_magic: bool) -> str:
    lines = content.splitlines(keepends=True)
    out: list[str] = []
    in_canvas1 = False
    in_ocharts_pi = False
    in_ocharts_shop = False
    saw_list = False
    shop_keys = {
        "systemName": system,
        "loginUser": user,
        "loginKey": key,
        "lastInstllDir": CHART_BASE,
        "EnableFulldbRebuild": "0",
        "ShowExpiredCharts": "1",
    }
    shop_seen: set[str] = set()

    for line in lines:
        stripped = line.strip()

        if stripped == "[Canvas/CanvasConfig1]":
            in_canvas1 = True
            out.append(line)
            continue
        if in_canvas1 and stripped.startswith("[") and stripped != "[Canvas/CanvasConfig1]":
            in_canvas1 = False

        if stripped == "[PlugIns/libo-charts_pi.so]":
            in_ocharts_pi = True
            in_ocharts_shop = False
            saw_list = False
            out.append(line)
            continue
        if stripped == "[PlugIns/ocharts]":
            in_ocharts_shop = True
            in_ocharts_pi = False
            shop_seen.clear()
            out.append(line)
            continue
        if stripped.startswith("[") and not stripped.startswith("[PlugIns/"):
            in_ocharts_pi = False
            in_ocharts_shop = False

        if strip_magic and stripped.startswith("ChartDir1="):
            path = stripped.split("=", 1)[1].split("^", 1)[0]
            out.append(f"ChartDir1={path}\n")
            continue

        if in_canvas1 and stripped.startswith("canvasShowOutlines="):
            out.append("canvasShowOutlines=0\n")
            continue
        if in_canvas1 and stripped.startswith("canvasQuilt="):
            out.append("canvasQuilt=1\n")
            continue

        if in_ocharts_pi and stripped.startswith("[PlugIns/"):
            if not saw_list:
                out.append(f"installedChartListData={BRITISH_ISLES_INFO}\n")
            in_ocharts_pi = False

        if in_ocharts_pi:
            if stripped.startswith("installedChartListData="):
                out.append(f"installedChartListData={BRITISH_ISLES_INFO}\n")
                saw_list = True
                continue
            if stripped.startswith("installedKeyFileData="):
                # Not a valid key; key files are auto-discovered in the chart dir.
                continue
            if stripped == "bEnabled=0":
                out.append("bEnabled=1\n")
                continue

        if in_ocharts_shop:
            matched = False
            for name, value in shop_keys.items():
                if stripped.startswith(f"{name}="):
                    out.append(f"{name}={value}\n")
                    shop_seen.add(name)
                    matched = True
                    break
            if matched:
                continue

        if stripped.startswith("ShowChartOutlines="):
            out.append("ShowChartOutlines=0\n")
            continue

        out.append(line)

    if in_ocharts_pi and not saw_list:
        out.append(f"installedChartListData={BRITISH_ISLES_INFO}\n")

    if in_ocharts_shop:
        for name, value in shop_keys.items():
            if name not in shop_seen:
                out.append(f"{name}={value}\n")

    return "".join(out)


def main() -> int:
    auth = load_shop_auth()
    if auth is None:
        print("Could not find o-charts shop credentials in OpenCPN logs", file=sys.stderr)
        return 1
    user, key, system = auth
    if not CONF.exists():
        print(f"Missing {CONF}", file=sys.stderr)
        return 1

    db_empty = not CHARTLIST.exists() or CHARTLIST.stat().st_size <= 64

    updated = patch(
        CONF.read_text(encoding="utf-8", errors="replace"),
        user, key, system, strip_magic=db_empty,
    )
    CONF.write_text(updated, encoding="utf-8")
    print("Patched opencpn.conf:")
    print(f"  - o-charts shop: systemName={system}, loginUser={user}")
    print("  - ShowExpiredCharts=1, canvasShowOutlines=0, canvasQuilt=1")
    print("  - British Isles chart set entry restored (unquoted)")

    if db_empty:
        print("chartlist.dat is empty: ChartDir1 fingerprint stripped.")
        print("Now start OpenCPN and run: Options -> Charts -> Chart Files ->")
        print("  tick 'Scan Charts and Update Database' -> OK  (takes ~2 min)")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
