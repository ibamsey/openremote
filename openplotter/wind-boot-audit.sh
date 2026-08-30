#!/usr/bin/env bash
# Boot-time read-only audit for NASA wind / serial port ownership.
#
# Snapshots state at +45s, +90s, +180s, +300s after power-on so we can
# reconstruct boot order and port contention without opening serial ports.
#
# Install: openplotter/install-wind-monitoring.sh
# Log:     /home/pi/wind-health/boot-audit.log
#
# Commands:
#   (no args)  run delayed snapshots in background (@reboot)
#   once       single snapshot now (for testing)
#   status     show log tail and next cron entries
set -u

LOG="${LOG:-/home/pi/wind-health/boot-audit.log}"
DELAYS="${DELAYS:-45 90 180 300}"
OPENCPN_CONF="${OPENCPN_CONF:-/home/pi/.opencpn/opencpn.conf}"
API="${API:-http://localhost:3000/signalk/v1/api/vessels/self}"

log_line() {
    mkdir -p "$(dirname "$LOG")"
    echo "$*" >> "$LOG"
}

uptime_s() {
    awk '{printf "%.1f", $1}' /proc/uptime 2>/dev/null || echo "?"
}

snapshot() {
    local ts mono
    ts="$(date '+%Y-%m-%d %H:%M:%S')"
    mono="$(uptime_s)"

    log_line "========== boot-audit ${ts} uptime=${mono}s =========="
    log_line "signalk.service=$(systemctl is-active signalk.service 2>/dev/null || echo unknown)"
    log_line "opencpn.running=$(pgrep -x opencpn >/dev/null && echo yes || echo no)"

    if [[ -f "$OPENCPN_CONF" ]]; then
        log_line "opencpn.DataConnections=$(grep -m1 '^DataConnections=' "$OPENCPN_CONF" 2>/dev/null || echo missing)"
        if grep -q 'ttyOP_' "$OPENCPN_CONF" 2>/dev/null; then
            log_line "opencpn.serial_ports=WARN ttyOP_* referenced in opencpn.conf"
        else
            log_line "opencpn.serial_ports=OK no ttyOP_* in conf"
        fi
    else
        log_line "opencpn.conf=missing"
    fi

    for dev in /dev/ttyAMA2 /dev/ttyAMA4 /dev/ttyAMA5; do
        if owners=$(lsof "$dev" 2>/dev/null | tail -n +2); then
            if [[ -n "$owners" ]]; then
                while IFS= read -r line; do
                    log_line "lsof ${dev}: ${line}"
                done <<< "$owners"
            else
                log_line "lsof ${dev}: not open"
            fi
        else
            log_line "lsof ${dev}: not open"
        fi
    done

    python3 - "$API" <<'PY' 2>/dev/null | while IFS= read -r line; do log_line "$line"; done
import json, sys, urllib.request

base = sys.argv[1]

def get(path):
    try:
        with urllib.request.urlopen(f"{base}/{path}", timeout=5) as r:
            return json.loads(r.read().decode())
    except Exception as e:
        return {"error": str(e)}

for path in (
    "navigation/position",
    "navigation/speedOverGround",
    "environment/wind/speedApparent",
    "environment/wind/angleApparent",
):
    d = get(path)
    if "error" in d:
        print(f"api.{path}=ERROR {d['error']}")
    else:
        print(
            f"api.{path}=value={d.get('value')} "
            f"ts={d.get('timestamp', '?')} source={d.get('$source', '?')}"
        )
PY

    log_line ""
}

run_delayed() {
    log_line "boot-audit: started delayed snapshots (${DELAYS})"
    local prev=0 d wait
    for d in $DELAYS; do
        wait=$((d - prev))
        prev=$d
        sleep "$wait"
        snapshot
    done
    log_line "boot-audit: finished delayed snapshots"
}

do_status() {
    echo "log=${LOG}"
    if [[ -f "$LOG" ]]; then
        echo "--- last 30 lines ---"
        tail -30 "$LOG"
    else
        echo "(no log yet)"
    fi
    echo "--- crontab (wind) ---"
    crontab -l 2>/dev/null | grep -E 'wind-boot-audit|wind-health-monitor' || echo "(not installed)"
}

case "${1:-}" in
    once)   snapshot; echo "snapshot appended to ${LOG}" ;;
    status) do_status ;;
    *)
        run_delayed &
        ;;
esac
