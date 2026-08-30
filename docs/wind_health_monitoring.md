# Wind health monitoring on OpenPlotter

Persistent, **non-invasive** logging and alerting for intermittent NASA wind (`ttyOP_4` @ 4800) failures on the boat. Designed so you can stop mid-voyage, review logs ashore, and continue diagnosis without guessing.

**Related:** [OpenPlotter README](../openplotter/README.md) (boot order, serial ownership), [NASA Wind debug protocol](../nasa-wind-simulator/docs/debug-protocol.md) (bench TDD), [OpenPlotter True Wind Setup](openplotter_true_wind_setup.md).

---

## Problem we are solving

Apparent wind (AWS/AWA) sometimes disappears while the rest of the stack works (GPS, charts, SignalK up). Historical logs for Thu 20 Aug 2026 **do not exist** on the Pi, so we could not post-mortem that day. This monitoring captures:

1. **Boot sequence** — who opens serial ports and when (read-only).
2. **Runtime faults** — GPS live but wind missing (the user-visible symptom).

It **never opens** `/dev/ttyOP_4` or `/dev/ttyAMA4` while SignalK is running.

---

## Architecture

```
Power on
   │
   ├─► wind-boot-audit.sh (@reboot)
   │      snapshots at +45s, +90s, +180s, +300s
   │      → wind-health/boot-audit.log
   │
   ├─► signalk.service (~44s monotonic)
   │
   └─► wind-health-monitor.py (every 1 min, cron)
          IF GPS fresh AND wind stale → ALERT + classify
          → wind-health/alerts.log
          AUTO_HEAL=0 (default) → log only
```

### Alert condition (no SOG threshold)

| Check | Threshold | Meaning |
|-------|-----------|---------|
| GPS fresh | `position` or `speedOverGround` updated within **120 s** | NMEA stack is live |
| Wind stale | `speedApparent` / `angleApparent` missing or older than **180 s** | Wind fault |

If GPS is also missing → **idle** (VHF off, no fix, or SignalK not ready). No false wind alerts at a dead dock.

---

## Pi files (after install)

| Path | Purpose |
|------|---------|
| `/home/pi/wind-boot-audit.sh` | Boot snapshots |
| `/home/pi/wind-health-monitor.py` | Runtime monitor |
| `/home/pi/wind-port-guard.py` | Optional auto-heal helper (stale port holders) |
| `/home/pi/restore-opencpn-config.py` | Optional auto-heal (SignalK-only OpenCPN) |
| `/home/pi/wind-health/monitor.env` | `AUTO_HEAL=0`, thresholds |
| `/home/pi/wind-health/boot-audit.log` | Boot timeline |
| `/home/pi/wind-health/monitor.log` | Every run (incl. idle/recovered) |
| `/home/pi/wind-health/alerts.log` | Faults only |
| `/home/pi/wind-health/state.json` | Internal dedup / MWV rate state |

---

## Install

From the **dev machine** (repo root), copy scripts to the Pi and install cron:

```powershell
scp openplotter/wind-boot-audit.sh openplotter/wind-health-monitor.py openplotter/install-wind-monitoring.sh openplotter/restore-opencpn-config.py nasa-wind-simulator/scripts/wind-port-guard.py pi@openplotter.local:/home/pi/

ssh pi@openplotter.local "bash /home/pi/install-wind-monitoring.sh"
```

Verify:

```bash
ssh pi@openplotter.local "/home/pi/wind-boot-audit.sh once; python3 /home/pi/wind-health-monitor.py status; crontab -l | grep wind"
```

---

## Classification (what alerts mean)

When an alert fires, the log line includes a `VERDICT=` tag:

| Verdict | Likely cause | First action ashore |
|---------|--------------|---------------------|
| `serial_contention` | 2+ processes on `ttyAMA4` | Check `boot-audit.log` + `lsof`; OpenCPN serial? stale `node`? |
| `opencpn_serial_likely` | `ttyOP_*` in `opencpn.conf` and OpenCPN running | Remove serial connections; use SignalK `localhost:3000` only |
| `port_not_open` | Nobody has wind port open | SignalK wind provider failed — check `journalctl -u signalk` |
| `low_mwv_rate` | SignalK open but few `$WIMWV` in raw log | Instrument power, cable, NASA base unit |
| `garbled_mwv` | Many MWV lines without clean `;N;$WIMWV` prefix | Contention or noise — correlate with OpenCPN start time |
| `api_stale_wind_paths` | MWV rate OK but API paths stale | SignalK parser/plugin issue (rare) |
| `unknown_check_logs` | Unclear | Run manual checklist below |

**Do not** run `cat /dev/ttyOP_4` while SignalK is up — it causes garbled reads and can worsen contention.

---

## Trip 1 — log only (recommended)

Leave `AUTO_HEAL=0` in `/home/pi/wind-health/monitor.env` (install default).

Sail normally. After the trip:

```bash
# Alerts summary
ssh pi@openplotter.local "cat /home/pi/wind-health/alerts.log"

# Boot timeline for the day
ssh pi@openplotter.local "grep boot-audit /home/pi/wind-health/boot-audit.log | tail -20"

# MWV rates by log file (copy analyze script or run on Pi)
ssh pi@openplotter.local "python3 /home/pi/analyze-signalk-logs.py 2>/dev/null || grep -c WIMWV /home/pi/.signalk/skserver-raw_2026*.log | tail -10"

# Pull logs to dev machine for archive
scp pi@openplotter.local:/home/pi/wind-health/*.log openplotter/wind-health-logs/
```

Correlate alert timestamps with:

- OpenCPN manual start (if you opened it mid-passage)
- Power cycles
- `boot-audit.log` port owners

---

## Trip 2+ — auto-heal

**Keep `AUTO_HEAL=0`** (install default). The post-boot ingest stall root cause is addressed by **`PRESERIALCOMMAND`** (`preserial-rca.sh`) — see [Wind post-boot ingest stall](wind_post_boot_ingest_stall.md). Auto-restart would mask regressions if the fix is removed or fails on a future OpenPlotter/SignalK upgrade.

The auto-heal code paths remain in the script for optional use only after deliberate review.

---

## Manual diagnosis checklist

When wind fails on the boat (or in alerts):

```bash
# 1. Quick state
python3 /home/pi/wind-health-monitor.py status

# 2. Port owner (expect one node PID)
sudo lsof /dev/ttyAMA4

# 3. SignalK API
curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent | python3 -m json.tool
curl -s http://localhost:3000/signalk/v1/api/vessels/self/navigation/position | python3 -m json.tool

# 4. MWV rate (~300+/min healthy; 10s spot check)
python3 /home/pi/check-wind-quick.py

# 5. Full acceptance (60s — bench/shore only)
bash /home/pi/verify-signalk-wind.sh

# 6. SignalK server errors (port lock messages live here, not raw NMEA log)
journalctl -u signalk -b 0 --no-pager | grep -iE 'lock|ttyAMA4|wind|error' | tail -30
```

### Healthy reference values

| Metric | Healthy |
|--------|---------|
| MWV in raw log | ~**30k+ / hour** (~500/min) |
| `lsof /dev/ttyAMA4` | **One** `node` (SignalK) |
| OpenCPN `DataConnections` | **SignalK only** — no `/dev/ttyOP_*` |
| API `speedApparent` | Numeric value, source `wind.WI` |

---

## Cron entries (installed)

```
@reboot /home/pi/wind-boot-audit.sh
* * * * * set -a && . /home/pi/wind-health/monitor.env && set +a && /usr/bin/python3 /home/pi/wind-health-monitor.py
```

Coexists with `opencpn-autoheal.sh` (`@reboot` + daily snapshot).

---

## Repo source files

| File | Role |
|------|------|
| `openplotter/wind-boot-audit.sh` | Boot audit |
| `openplotter/wind-health-monitor.py` | Runtime monitor |
| `openplotter/install-wind-monitoring.sh` | Pi installer (logging) |
| `openplotter/preserial-rca.sh` | **Wind ingest fix** — `PRESERIALCOMMAND` hook |
| `openplotter/install-rca-experiments.sh` | Deploy preserial fix + optional boot timeline |
| `nasa-wind-simulator/scripts/wind-port-guard.py` | Stale PID cleanup |
| `openplotter/restore-opencpn-config.py` | Known-good OpenCPN |
| `nasa-wind-simulator/scripts/analyze-signalk-logs.py` | Post-trip MWV/garbled summary |
| `nasa-wind-simulator/scripts/verify-signalk-wind.sh` | Full GREEN test |

---

## Persistence tips

- **Journal:** consider `Storage=persistent` for systemd journal so `journalctl -u signalk` survives reboots (port-lock messages).
- **Config sync:** after any boat-side config change, run `openplotter/sync-config.ps1` so the repo has a reference copy.
- **Archive trip logs:** copy `/home/pi/wind-health/*.log` off the Pi after each voyage.

---

## Related verification

After a boat trip or config change, also run:

```bash
python3 /home/pi/verify-true-wind.py   # apparent + true wind consistency
bash /home/pi/verify-signalk-wind.sh    # MWV rate + apparent API
```

See [True Wind Validation](../nasa-wind-simulator/docs/true-wind-validation.md) and [OpenPlotter True Wind Setup](openplotter_true_wind_setup.md).

---

## Decision log (why this design)

| Choice | Rationale |
|--------|-----------|
| GPS-fresh gate, not SOG | If GPS NMEA is flowing, wind should be too; simpler than speed thresholds |
| Log-only first trip | Avoid restart loops or masking bugs while investigating root cause |
| Boot audit separate | Captures post-reboot state; helped prove 2026-08-30 stall |
| No auto-heal during RCA | Fix deployed; keep `AUTO_HEAL=0` to catch regressions — see [wind_post_boot_ingest_stall.md](wind_post_boot_ingest_stall.md) |
