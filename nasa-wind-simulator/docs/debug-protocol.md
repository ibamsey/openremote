# Wind Debug Protocol (Intermittent AWS / MWV starvation)

Structured test procedure for the Aug 2026 failure: wind speed absent or garbled while OpenPlotter/SignalK otherwise running.

**Documented failure modes:** See [Wind post-boot ingest stall](wind_post_boot_ingest_stall.md) (root cause + fix, 2026-08-30) and serial port contention (bench inject only). **Mode A fix:** deploy `openplotter/preserial-rca.sh` via `install-rca-experiments.sh` on the Pi.

Context: [openplotter/README.md](../../openplotter/README.md), [Wind health monitoring](wind_health_monitoring.md).

---

## Known failure modes (symptoms can overlap)

| Mode | Symptom | Proven? | Evidence |
|------|---------|---------|----------|
| **A. Post-boot ingest stall** | SignalK up, one port owner, API 404, MWV log frozen | **Yes (bench 2026-08-30)** | [wind_post_boot_ingest_stall.md](wind_post_boot_ingest_stall.md) — **fix:** `PRESERIALCOMMAND` |
| **B. Serial port contention** | 2+ owners or OpenCPN serial; garbled/low MWV | **Inject only** | `test-opencpn-first.py` RED test |
| **C. Instrument / wiring** | Zero MWV, single owner, no TX | Plausible on boat | Aug 20 symptom; no logs |
| **D. Stale process / lock** | `Cannot lock port` in journal; API 404 | Observed in dev | `wind-port-guard.py` |

Do **not** assume Mode B from symptom alone.

---

## Historical observations (cause not always proven)

| Observation | Log / config evidence | Likely mode | Certainty |
|---------------|----------------------|-------------|-----------|
| No wind Thu 20 Aug | No Aug 20 raw logs | C or A | Low |
| ~35k MWV/h Fri 21 afternoon | SignalK raw logs | Healthy | High |
| Garbled NMEA when probing port Sun | User report | B if OpenCPN also open | Medium |
| Aug 26: 3 MWV all day | Raw log count | **A?** | Hypothesis |
| Bench reboot 2026-08-30 | Boot audit + verify FAIL → restart OK | **A** | High |

---

## Preconditions

- NASA emulator or real instrument on `ttyOP_4` @ 4800
- SignalK `wind` provider **enabled**, **logging: true**
- OpenCPN: **no** serial connections to `ttyOP_*`
- OpenCPN → SignalK `localhost:3000` only
- **Never** `cat /dev/ttyOP_4` while SignalK runs (creates false “garbled” evidence)

---

## Boot sequence matrix

| Monotonic (approx) | Check | Pass |
|--------------------|-------|------|
| 0 s | Emulator/instrument TX | MWV visible within 2 s (mirror or Pi log) |
| ~44 s | `systemctl is-active signalk` | active |
| ~44 s | `lsof /dev/ttyAMA4` | exactly one `node` PID |
| ~45 s | `grep -c WIMWV` today's raw log | count **increasing** |
| ~50 s | `curl .../environment/wind/speedApparent` | non-null, `$source: wind` |
| ~3 min | ESP32 display on AP | WebSocket wind paths updating |

**Important:** `signalk active` + single owner is **not sufficient** — Mode A can fail steps 4–5. See post-boot stall doc.

Use `journalctl -b 0 -o short-monotonic` — Pi RTC can be wrong; use monotonic time within a boot.

---

## Automated check

```bash
bash /path/to/nasa-wind-simulator/scripts/verify-signalk-wind.sh
```

`MIN_MWV_PER_MIN=300` for ~10 Hz emulator.

On failure: capture [incident bundle](wind_post_boot_ingest_stall.md#root-cause-investigation-no-auto-heal) **before** restarting SignalK if investigating root cause.

---

## Contention reproduction (bench inject only — Mode B)

1. **Baseline:** emulator only, SignalK only → verify → PASS
2. **Fault inject:** OpenCPN serial on `ttyOP_4` (see `inject-opencpn-wind-serial.py`)
3. **Observe:** MWV rate drops sharply; may see garbled lines
4. **Recovery:** Remove OpenCPN serial / stop OpenCPN

Reference garbled line: [fixtures/mwv-garbled-samples.txt](../fixtures/mwv-garbled-samples.txt).

---

## RCA checklist

| Layer | Command / check | Healthy | Failed |
|-------|-----------------|---------|--------|
| TX source | Emulator `status` / USB mirror | 10 Hz | dropout or power |
| Exclusivity | `lsof /dev/ttyAMA4` | 1 owner | 2+ PIDs → Mode B |
| Ingest | MWV delta over 10 s | increasing | flat → Mode A or C |
| Parse | API `$source` | `wind.WI` | 404 / stale |
| Journal | `journalctl -u signalk -b 0` | no lock errors | `Cannot lock` → Mode D |
| True wind | `directionTrue`, wind `speedOverGround` | `derived-data` | null (needs SOG/HDG) |

---

## Enforcement (config — not runtime auto-heal)

1. OpenCPN → SignalK network only; no `ttyOP_*` serial
2. SignalK sole owner of serial ports in normal operation
3. Debug via SignalK logs + API + `/home/pi/wind-health/*.log`
4. **Do not** auto-restart SignalK on stall while investigating root cause

---

## Prevention (operational)

- Prefer `sudo shutdown -h now` before power-off
- Sync config to repo: [sync-config.ps1](../../openplotter/sync-config.ps1)
- Boot audit + health monitor: [wind_health_monitoring.md](wind_health_monitoring.md)
- Archive bogus `skserver-raw_2080*.log` if RTC was wrong

---

## Emulator scenarios

| Scenario | Use |
|----------|-----|
| `scenario replay` | Normal traffic |
| `scenario dropout` | Zero TX (upstream failure simulation) |
| `scenario steady` + known AWA | Direction validation |
| Power-cycle Pi only | Reproduce Mode A |
