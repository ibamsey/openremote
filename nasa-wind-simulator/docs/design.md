# NASA Wind Emulator — Design

## Purpose

Replace the boat-mounted NASA Clipper wireless wind base unit on the bench. The real instrument outputs `$WIMWV` on `/dev/ttyOP_4` @ 4800 baud; SignalK provider `wind` parses AWA/AWS. Without the instrument, development and debug of intermittent wind failures is blocked.

## Architecture

```mermaid
flowchart LR
  subgraph emulator [ESP32 dev board]
    CLI[USB CLI 115200]
    Scenarios[Scenario engine]
    Gen[MWV generator]
    UART2[UART2 TX GPIO17]
  end
  subgraph pi [OpenPlotter]
    SK[SignalK wind provider]
    DD[Derived Data groundWind]
  end
  subgraph display [ESP32 e-paper OpenRemote]
    WS[WebSocket client]
  end
  CLI --> Scenarios --> Gen
  Gen --> UART2
  Gen -. mirror .-> CLI
  UART2 -->|ttyOP_4 4800| SK
  SK --> DD
  DD --> WS
```

## Components

| File | Role |
|------|------|
| `mwv_generator.cpp` | Build `$WIMWV` + XOR checksum |
| `scenarios.cpp` | steady, ramp, gust, dropout, replay |
| `replay_data.cpp` | Embedded sentences from boat logs |
| `main.cpp` | USB CLI, UART2 @ 4800, main loop |

## Scenarios

| Mode | Use |
|------|-----|
| **replay** | Byte-compatible output from captured logs (default) |
| **steady** | Fixed AWA/AWS for direction tests |
| **ramp** | Changing values for UI refresh tests |
| **gust** | Speed spikes |
| **dropout** | Zero TX — reproduces Aug 20 MWV starvation |

## Non-goals

- Does not compute true wind (OpenPlotter Derived Data + sksim/GPS do that)
- Does not connect to WiFi or SignalK directly
- Does not replace sksim for SOG/heading bench tests

## PlatformIO

Standalone project in this directory:

```bash
cd nasa-wind-simulator
pio run -e nasa-wind-emulator -t upload
```

Board: ESP32 dev module (`esp32dev`) on bench USB; optional `nasa-wind-emulator-s3` for ESP32-S3-DevKitC-1.
