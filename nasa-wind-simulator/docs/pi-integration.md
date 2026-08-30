# Pi integration checklist

End-to-end test: ESP32 emulator UART2 TX → OpenPlotter `ttyOP_4` @ 4800.

## Wiring

| Emulator (ESP32 dev) | OpenPlotter |
|----------------------|-------------|
| GPIO17 (UART2 TX) | `ttyOP_4` **RX** (instrument input) |
| GND | GND |

**Polarity:** direct Pi GPIO (GPIO9/RXD4) needs **standard TTL** (`invert=false`). OpenPlotter NMEA terminals need **NMEA invert** (`invert=true`).

**Line endings:** bench emulator defaults **CRLF** for reliable SignalK ingest on direct GPIO. Real NASA instrument uses CR-only (see [nmea-mwv-reference.md](nmea-mwv-reference.md)); use `crlf off` to match boat bytes exactly.

Do **not** connect emulator USB to Pi — USB stays on dev PC for CLI @ 115200.

## Steps

1. Flash emulator: `pio run -e nasa-wind-emulator -t upload` (ESP32 dev on COM4)
2. Confirm local output: `scripts/monitor-mwv.ps1 -Port COM4 -Seconds 15` → ~10 MWV/s
3. Wire TX/GND to Pi wind serial input
4. On Pi:

   ```bash
   bash ~/verify-signalk-wind.sh
   ```

   Or from repo: `nasa-wind-simulator/scripts/verify-signalk-wind.sh`

5. Expect:
   - `lsof /dev/ttyAMA4` → single `node` (SignalK)
   - MWV delta ≥ 300/min (10 Hz)
   - API `speedApparent` / `angleApparent` with `$source: wind`

## Status (2026-08-29)

| Step | Status |
|------|--------|
| Firmware build/upload (ESP32 dev COM4) | Done |
| Physical UART GPIO17 → Pi GPIO9 / ttyAMA4 | Done |
| SignalK verify (`verify-signalk-wind.sh`) | **PASS** (597 MWV/60s, API `$source: wind.WI`) |
| Port exclusivity (`wind-port-guard.py`) | OK — kill stale `node` if `lsof` shows 2+ owners |
| Dropout/recovery scenario | PASS — MWV stops on `scenario dropout`, recovers on `scenario replay` |
| OpenCPN serial contention | No `ttyOP_*` in live opencpn.conf |
| Boat-side wind monitor | [Wind health monitoring](../../docs/wind_health_monitoring.md) — `AUTO_HEAL=0` default |

Historical validation: Aug 21–27 boat logs show ~35.8k `$WIMWV`/hour when port was exclusive ([fixtures/](fixtures/)).

## True wind follow-up

With emulator providing AWA/AWS, enable sksim for SOG/heading and run [true-wind-validation.md](true-wind-validation.md) acceptance matrix.
