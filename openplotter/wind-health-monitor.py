#!/usr/bin/env python3
"""
Runtime wind health monitor for OpenPlotter.

Alert when GPS data is fresh but apparent wind (AWA/AWS) is missing or stale.
Read-only by default (AUTO_HEAL=0). Never opens the wind serial port.

Install: openplotter/install-wind-monitoring.sh
Logs:    /home/pi/wind-health/monitor.log
         /home/pi/wind-health/alerts.log

Environment:
  AUTO_HEAL=0|1          default 0 — log only; 1 enables safe remediation
  GPS_FRESH_SEC=120      GPS considered live if updated within this window
  WIND_STALE_SEC=180     wind fault if stale this long while GPS is fresh
  ALERT_REPEAT_SEC=900   re-log same incident at most every 15 min
  API_BASE               SignalK REST base URL
"""

from __future__ import annotations

import glob
import json
import os
import re
import subprocess
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime, timezone
from pathlib import Path

API_BASE = os.environ.get(
    "API_BASE", "http://localhost:3000/signalk/v1/api/vessels/self"
)
GPS_FRESH_SEC = int(os.environ.get("GPS_FRESH_SEC", "120"))
WIND_STALE_SEC = int(os.environ.get("WIND_STALE_SEC", "180"))
ALERT_REPEAT_SEC = int(os.environ.get("ALERT_REPEAT_SEC", "900"))
AUTO_HEAL = os.environ.get("AUTO_HEAL", "0").strip() in ("1", "true", "yes")

HEALTH_DIR = Path(os.environ.get("WIND_HEALTH_DIR", "/home/pi/wind-health"))
MONITOR_LOG = HEALTH_DIR / "monitor.log"
ALERT_LOG = HEALTH_DIR / "alerts.log"
STATE_FILE = HEALTH_DIR / "state.json"

WIND_DEV = os.environ.get("WIND_DEV", "/dev/ttyAMA4")
SK_LOG_DIR = Path(os.environ.get("SK_LOG_DIR", "/home/pi/.signalk"))
OPENCPN_CONF = Path(os.environ.get("OPENCPN_CONF", "/home/pi/.opencpn/opencpn.conf"))
RESTORE_OPENCPN = Path(
    os.environ.get(
        "RESTORE_OPENCPN",
        "/home/pi/restore-opencpn-config.py",
    )
)
PORT_GUARD = Path(
    os.environ.get("PORT_GUARD", "/home/pi/wind-port-guard.py")
)


def log(msg: str, *, alert: bool = False) -> None:
    HEALTH_DIR.mkdir(parents=True, exist_ok=True)
    line = f"{datetime.now().strftime('%Y-%m-%d %H:%M:%S')} {msg}\n"
    with MONITOR_LOG.open("a") as f:
        f.write(line)
    if alert:
        with ALERT_LOG.open("a") as f:
            f.write(line)


def load_state() -> dict:
    if STATE_FILE.exists():
        try:
            return json.loads(STATE_FILE.read_text())
        except (json.JSONDecodeError, OSError):
            pass
    return {}


def save_state(state: dict) -> None:
    HEALTH_DIR.mkdir(parents=True, exist_ok=True)
    STATE_FILE.write_text(json.dumps(state, indent=2))


def parse_ts(ts: str | None) -> float | None:
    if not ts:
        return None
    try:
        if ts.endswith("Z"):
            ts = ts[:-1] + "+00:00"
        return datetime.fromisoformat(ts.replace("Z", "+00:00")).timestamp()
    except ValueError:
        return None


def api_get(path: str) -> dict | None:
    url = f"{API_BASE}/{path}"
    try:
        with urllib.request.urlopen(url, timeout=5) as resp:
            return json.loads(resp.read().decode())
    except (urllib.error.URLError, TimeoutError, json.JSONDecodeError):
        return None


def age_sec(ts: str | None) -> float | None:
    t = parse_ts(ts)
    if t is None:
        return None
    return time.time() - t


def gps_fresh() -> tuple[bool, str]:
    """True if position or SOG was updated recently."""
    best_age: float | None = None
    detail: list[str] = []

    for path in ("navigation/position", "navigation/speedOverGround"):
        d = api_get(path)
        if not d or d.get("value") is None:
            detail.append(f"{path}=missing")
            continue
        ts = d.get("timestamp")
        age = age_sec(ts)
        src = d.get("$source", "?")
        if age is not None:
            detail.append(f"{path} age={age:.0f}s source={src}")
            if best_age is None or age < best_age:
                best_age = age
        else:
            detail.append(f"{path} no_ts source={src}")

    if best_age is not None and best_age <= GPS_FRESH_SEC:
        return True, "; ".join(detail)
    return False, "; ".join(detail) or "no gps paths"


def wind_fresh() -> tuple[bool, str]:
    ages: list[float] = []
    detail: list[str] = []

    for path in ("environment/wind/speedApparent", "environment/wind/angleApparent"):
        d = api_get(path)
        if not d or d.get("value") is None:
            detail.append(f"{path}=missing")
            continue
        ts = d.get("timestamp")
        age = age_sec(ts)
        src = d.get("$source", "?")
        if age is not None:
            ages.append(age)
            detail.append(f"{path} age={age:.0f}s source={src} val={d.get('value')}")
        else:
            detail.append(f"{path} no_ts")

    if not ages:
        return False, "; ".join(detail)

    worst = max(ages)
    if worst <= WIND_STALE_SEC:
        return True, "; ".join(detail)
    return False, f"stale worst={worst:.0f}s; " + "; ".join(detail)


def lsof_wind() -> tuple[int, list[str]]:
    r = subprocess.run(["lsof", WIND_DEV], capture_output=True, text=True)
    lines = [l for l in r.stdout.splitlines()[1:] if l.strip()]
    return len(lines), lines


def newest_wind_log() -> Path | None:
    logs = glob.glob(str(SK_LOG_DIR / "skserver-raw_*.log"))
    if not logs:
        return None
    today = time.strftime("%Y-%m-%d")
    today_logs = [p for p in logs if f"skserver-raw_{today}" in os.path.basename(p)]
    if today_logs:
        return Path(max(today_logs, key=os.path.getmtime))
    real = [
        p
        for p in logs
        if re.search(r"skserver-raw_20(2[0-9]|1[6-9])", os.path.basename(p))
    ]
    pool = real or logs
    return Path(max(pool, key=os.path.getmtime)) if pool else None


def mwv_stats() -> tuple[int, int, int]:
    """Return (total_mwv, clean_mwv, garbled_mwv) from newest log tail."""
    path = newest_wind_log()
    if not path or not path.exists():
        return 0, 0, 0
    try:
        data = path.read_bytes()
    except OSError:
        return 0, 0, 0
    total = data.count(b"WIMWV")
    clean = data.count(b";N;$WIMWV")
    garbled = max(0, total - clean)
    return total, clean, garbled


def mwv_rate_per_min(state: dict) -> float | None:
    path = newest_wind_log()
    if not path or not path.exists():
        return None
    try:
        count = path.read_bytes().count(b"WIMWV")
    except OSError:
        return None
    now = time.time()
    prev = state.get("mwv_count")
    prev_t = state.get("mwv_time")
    state["mwv_count"] = count
    state["mwv_time"] = now
    if prev is None or prev_t is None:
        return None
    dt = now - prev_t
    if dt < 30:
        return None
    return (count - prev) / dt * 60.0


def opencpn_serial_config() -> bool:
    if not OPENCPN_CONF.exists():
        return False
    try:
        text = OPENCPN_CONF.read_text(errors="replace")
    except OSError:
        return False
    return "ttyOP_" in text and "DataConnections=" in text


def classify(state: dict) -> str:
    owners, lines = lsof_wind()
    total, clean, garbled = mwv_stats()
    rate = mwv_rate_per_min(state)
    serial_cfg = opencpn_serial_config()
    opencpn_up = subprocess.run(
        ["pgrep", "-x", "opencpn"], capture_output=True
    ).returncode == 0

    parts = [
        f"port_owners={owners}",
        f"mwv_total={total} clean={clean} garbled={garbled}",
    ]
    if rate is not None:
        parts.append(f"mwv_per_min={rate:.0f}")
    if serial_cfg:
        parts.append("opencpn_conf=WARN ttyOP_* serial configured")
    if opencpn_up:
        parts.append("opencpn=running")
    if owners > 1:
        parts.append("VERDICT=serial_contention")
    elif owners == 0:
        parts.append("VERDICT=port_not_open")
    elif serial_cfg and opencpn_up:
        parts.append("VERDICT=opencpn_serial_likely")
    elif rate is not None and rate < 60:
        parts.append("VERDICT=low_mwv_rate")
    elif total > 0 and garbled > clean:
        parts.append("VERDICT=garbled_mwv")
    elif rate is not None and rate >= 300:
        parts.append("VERDICT=api_stale_wind_paths")
    else:
        parts.append("VERDICT=unknown_check_logs")

    for line in lines:
        parts.append(f"lsof: {line}")
    return " | ".join(parts)


def maybe_heal(classification: str) -> list[str]:
    if not AUTO_HEAL:
        return ["auto_heal=disabled"]

    actions: list[str] = []

    if "serial_contention" in classification or "VERDICT=port_not_open" in classification:
        if PORT_GUARD.exists():
            r = subprocess.run(
                [sys.executable, str(PORT_GUARD)],
                capture_output=True,
                text=True,
            )
            actions.append(f"wind-port-guard exit={r.returncode} {r.stdout.strip()}")
            if r.returncode != 0:
                subprocess.run(
                    ["sudo", "systemctl", "restart", "signalk.service"],
                    check=False,
                )
                actions.append("signalk.service restart requested")
        else:
            actions.append("wind-port-guard missing — skipped")

    if "ttyOP_* serial configured" in classification:
        opencpn_up = subprocess.run(
            ["pgrep", "-x", "opencpn"], capture_output=True
        ).returncode == 0
        if opencpn_up:
            actions.append(
                "opencpn serial in conf but OpenCPN running — manual restart needed"
            )
        elif RESTORE_OPENCPN.exists():
            r = subprocess.run(
                [sys.executable, str(RESTORE_OPENCPN)],
                capture_output=True,
                text=True,
            )
            actions.append(f"restore-opencpn-config exit={r.returncode}")
        else:
            actions.append("restore-opencpn-config.py missing — skipped")

    return actions or ["auto_heal=nothing_applicable"]


def should_alert(state: dict, fault: bool) -> bool:
    now = time.time()
    if not fault:
        state.pop("alert_since", None)
        state.pop("last_alert", None)
        return False

    if "alert_since" not in state:
        state["alert_since"] = now

    last = state.get("last_alert", 0)
    if now - last >= ALERT_REPEAT_SEC:
        state["last_alert"] = now
        return True
    return False


def cmd_status() -> int:
    print(f"monitor_log={MONITOR_LOG}")
    print(f"alert_log={ALERT_LOG}")
    print(f"AUTO_HEAL={AUTO_HEAL}")
    gps_ok, gps_d = gps_fresh()
    wind_ok, wind_d = wind_fresh()
    print(f"gps_fresh={gps_ok} ({gps_d})")
    print(f"wind_fresh={wind_ok} ({wind_d})")
    state = load_state()
    print(f"classify: {classify(state)}")
    if ALERT_LOG.exists():
        print("--- last alerts ---")
        print("".join(ALERT_LOG.read_text().splitlines(True)[-10:]), end="")
    return 0


def cmd_run() -> int:
    state = load_state()
    gps_ok, gps_detail = gps_fresh()
    wind_ok, wind_detail = wind_fresh()

    if not gps_ok:
        log(f"idle gps_not_fresh ({gps_detail})")
        state.pop("alert_since", None)
        save_state(state)
        return 0

    if wind_ok:
        if state.get("alert_since"):
            log(f"recovered wind_ok ({wind_detail})")
        state.pop("alert_since", None)
        state.pop("last_alert", None)
        save_state(state)
        return 0

    fault = True
    if not should_alert(state, fault):
        save_state(state)
        return 0

    verdict = classify(state)
    msg = f"ALERT gps_ok wind_stale | gps: {gps_detail} | wind: {wind_detail} | {verdict}"
    log(msg, alert=True)

    for action in maybe_heal(verdict):
        log(f"  heal: {action}", alert=True)

    save_state(state)
    return 1


def main() -> int:
    if len(sys.argv) > 1 and sys.argv[1] == "status":
        return cmd_status()
    try:
        return cmd_run()
    except Exception as e:
        log(f"ERROR monitor crashed: {e}", alert=True)
        return 2


if __name__ == "__main__":
    sys.exit(main())
