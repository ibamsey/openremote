#!/bin/bash
# Install Experiment A (boot timeline) + B (PRESERIALCOMMAND) on OpenPlotter Pi.
set -euo pipefail

PI_HOME="${PI_HOME:-/home/pi}"
SCRIPTS=(preserial-rca.sh boot-timeline.sh trial-check.sh)

for s in "${SCRIPTS[@]}"; do
  src="/home/pi/${s}.crlf"
  if [[ -f "$src" ]]; then
    sed -i 's/\r$//' "$src"
    mv "$src" "${PI_HOME}/${s}"
    chmod +x "${PI_HOME}/${s}"
  elif [[ -f "${PI_HOME}/${s}" ]]; then
    sed -i 's/\r$//' "${PI_HOME}/${s}"
    chmod +x "${PI_HOME}/${s}"
  fi
done

# Experiment A: boot timeline service (runs in background at reboot)
sudo tee /etc/systemd/system/wind-boot-timeline.service >/dev/null <<'UNIT'
[Unit]
Description=Wind ingest boot timeline (RCA experiment A)
After=local-fs.target
DefaultDependencies=no

[Service]
Type=simple
User=pi
ExecStart=/home/pi/boot-timeline.sh
StandardOutput=journal
StandardError=journal

[Install]
WantedBy=multi-user.target
UNIT

# Experiment B: PRESERIALCOMMAND via signalk drop-in
sudo mkdir -p /etc/systemd/system/signalk.service.d
sudo tee /etc/systemd/system/signalk.service.d/preserial-rca.conf >/dev/null <<'DROPIN'
[Service]
Environment=PRESERIALCOMMAND=/home/pi/preserial-rca.sh
DROPIN

sudo systemctl daemon-reload
sudo systemctl enable wind-boot-timeline.service

echo "Installed:"
echo "  Experiment A: wind-boot-timeline.service (enabled)"
echo "  Experiment B: PRESERIALCOMMAND=/home/pi/preserial-rca.sh"
echo "  Logs: /home/pi/wind-health/boot-timeline/"
systemctl is-enabled wind-boot-timeline.service
grep PRESERIAL /etc/systemd/system/signalk.service.d/preserial-rca.conf
