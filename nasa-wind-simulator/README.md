# NASA Wind Simulator

Bench substitute for the boat's **NASA Clipper** wind instrument. Outputs NMEA 0183 `$WIMWV` sentences at **4800 baud** so OpenPlotter SignalK can consume apparent wind (AWA/AWS) without the physical mast unit.

Part of the [OpenRemote](../README.md) project. See [docs/design.md](docs/design.md) for architecture.

## Quick start

Default env targets **ESP32 dev** (`esp32dev`, COM4 on bench). For ESP32-S3 use `nasa-wind-emulator-s3`.

```bash
cd nasa-wind-simulator
pio run -e nasa-wind-emulator -t upload -t monitor
```

Default: **replay** scenario — cycles real sentences captured from OpenPlotter `skserver-raw` logs ([fixtures/](fixtures/)).

### Serial CLI (USB @ 115200)

| Command | Description |
|---------|-------------|
| `scenario replay` | Play captured boat sentences (default) |
| `scenario steady` | Fixed AWA/AWS from `set` values |
| `scenario ramp` | Slowly varying AWA/AWS |
| `scenario gust` | Periodic speed spikes |
| `scenario dropout` | Stop TX (simulates Aug 20 failure) |
| `set awa 270` | Set angle degrees |
| `set aws 12.5` | Set speed knots |
| `rate 10` | Updates per second (1–20) |
| `crlf on\|off` | Line ending (default **off** = CR only) |
| `mirror on\|off` | Echo NMEA to USB (default on) |
| `status` | Show config |

## Wiring

### Bench test (USB only)

Connect ESP32 dev board via USB. With `mirror on`, NMEA appears on the serial monitor — use [scripts/monitor-mwv.ps1](scripts/monitor-mwv.ps1) on a second terminal if needed.

### OpenPlotter integration

| ESP32 | Pi |
|-------|-----|
| **UART2 TX** (GPIO17) | `ttyOP_4` RX |
| **GND** | GND |

SignalK `wind` provider must remain the **only** process reading `ttyOP_4`. Do not open the port in OpenCPN or minicom while SignalK runs.

See [docs/pi-integration.md](docs/pi-integration.md) for wiring and end-to-end checklist.

## Pi integration

1. Wire UART2 TX → Pi wind serial input @ 4800
2. On Pi: `bash scripts/verify-signalk-wind.sh`
3. Expect MWV count rising (~600/min at 10 Hz) and API `$source: wind`

SSH target when on home LAN: `pi@10.0.2.106` (or `pi@10.42.0.1` on hotspot).

## Related docs

| Doc | Purpose |
|-----|---------|
| [nmea-mwv-reference.md](docs/nmea-mwv-reference.md) | Sentence format, checksum, boat measurements |
| [debug-protocol.md](docs/debug-protocol.md) | Intermittent wind RCA and test matrix |
| [true-wind-validation.md](docs/true-wind-validation.md) | TWD/TWS SignalK paths + ESP32 display audit |
| [pi-integration.md](docs/pi-integration.md) | Wiring UART to `ttyOP_4`, verify script on Pi |
| [../openplotter/README.md](../openplotter/README.md) | Pi serial ownership, MWV diagnostics |
| [../docs/openplotter_true_wind_setup.md](../docs/openplotter_true_wind_setup.md) | Derived Data `groundWind` |

## Fixtures

Real `$WIMWV` lines extracted from `/home/pi/.signalk/skserver-raw_*.log`:

```bash
python3 ../openplotter/extract-mwv-fixtures.py skserver-raw_2026-08-21T16.log
```

See [fixtures/README.md](fixtures/README.md).
