#!/usr/bin/env bash
# Install wind boot audit + runtime health monitor on OpenPlotter.
#
# Copy these files to /home/pi/ first (from repo root on dev machine):
#   openplotter/wind-boot-audit.sh
#   openplotter/wind-health-monitor.py
#   openplotter/install-wind-monitoring.sh
#   openplotter/restore-opencpn-config.py
#   nasa-wind-simulator/scripts/wind-port-guard.py
#
# Then on the Pi:
#   bash /home/pi/install-wind-monitoring.sh
#
# See docs/wind_health_monitoring.md
set -euo pipefail

PI_HOME="${PI_HOME:-/home/pi}"
MARKER="# wind-health-monitoring (openplotter)"

install -d "$PI_HOME/wind-health"
chmod 755 "$PI_HOME/wind-boot-audit.sh" "$PI_HOME/wind-health-monitor.py" "$PI_HOME/install-wind-monitoring.sh" 2>/dev/null || true

for f in wind-boot-audit.sh wind-health-monitor.py; do
    [[ -f "$PI_HOME/$f" ]] || { echo "ERROR missing $PI_HOME/$f"; exit 1; }
    chmod 755 "$PI_HOME/$f"
done

for f in wind-port-guard.py restore-opencpn-config.py; do
    if [[ -f "$PI_HOME/$f" ]]; then
        chmod 755 "$PI_HOME/$f"
    else
        echo "WARN optional $PI_HOME/$f not found (auto-heal will skip)"
    fi
done

# Default: log only — enable after first boat trip validation
ENV_FILE="$PI_HOME/wind-health/monitor.env"
if [[ ! -f "$ENV_FILE" ]]; then
    cat > "$ENV_FILE" <<'EOF'
# Wind health monitor — see docs/wind_health_monitoring.md
AUTO_HEAL=0
GPS_FRESH_SEC=120
WIND_STALE_SEC=180
ALERT_REPEAT_SEC=900
EOF
    chown pi:pi "$ENV_FILE" 2>/dev/null || true
fi

CRON_TMP="$(mktemp)"
crontab -l 2>/dev/null | grep -v "wind-boot-audit.sh" | grep -v "wind-health-monitor.py" | grep -v "$MARKER" > "$CRON_TMP" || true
{
    cat "$CRON_TMP"
    echo "$MARKER"
    echo "@reboot $PI_HOME/wind-boot-audit.sh"
    echo "* * * * * set -a && . $PI_HOME/wind-health/monitor.env && set +a && /usr/bin/python3 $PI_HOME/wind-health-monitor.py"
} | crontab -
rm -f "$CRON_TMP"

echo "Installed wind monitoring."
echo "  boot audit log:  $PI_HOME/wind-health/boot-audit.log"
echo "  monitor log:     $PI_HOME/wind-health/monitor.log"
echo "  alerts log:      $PI_HOME/wind-health/alerts.log"
echo "  config:          $ENV_FILE (AUTO_HEAL=0)"
echo ""
echo "Test now:"
echo "  $PI_HOME/wind-boot-audit.sh once"
echo "  python3 $PI_HOME/wind-health-monitor.py status"
echo ""
crontab -l | grep -A2 "wind-health"
