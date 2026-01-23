# TikiRemote - Marine Instrument Display

A standalone marine instrument display for sailing vessels, built on ESP32-S3 with a 5.79" e-paper screen. Connects to [SignalK](https://signalk.org/) via WebSocket to display real-time navigation data.

## Features

- **Real-time marine data** from SignalK server
- **E-paper display** (792×272, 1-bit) for sunlight readability and low power
- **WiFi connectivity** with automatic reconnection and BSSID locking
- **LVGL 9 UI** with EEZ Studio-generated screens
- **Thread-safe** data handling with FreeRTOS

## Hardware

| Component | Model |
|-----------|-------|
| MCU | ESP32-S3-DevKitC-1 (8MB Flash, 8MB PSRAM) |
| Display | CrowPanel 5.79" E-Paper (GDEY0579T93) |
| Server | OpenPlotter (Raspberry Pi) running SignalK |

## Displayed Instruments

| Instrument | SignalK Path | Units |
|------------|--------------|-------|
| Apparent Wind Speed (AWS) | `environment.wind.speedApparent` | knots |
| Apparent Wind Angle (AWA) | `environment.wind.angleApparent` | degrees |
| True Wind Direction (TWD) | `environment.wind.directionTrue` | degrees |
| Speed Over Ground (SOG) | `navigation.speedOverGround` | knots |
| Course Over Ground (COG) | `navigation.courseOverGroundTrue` | degrees |
| Heading (HDG) | `navigation.headingTrue` | degrees |
| Depth | `environment.depth.belowTransducer` | meters |

## Project Structure

```
TikiRemote/
├── include/
│   ├── config.h              # WiFi, SignalK, display configuration
│   ├── wifi_manager.h        # WiFi connection management
│   ├── display_manager.h     # E-paper + LVGL integration
│   ├── signalk_client.h      # WebSocket client for SignalK
│   ├── instrument_data.h     # Data processing + UI updates
│   └── lv_conf.h             # LVGL configuration
├── src/
│   ├── main.cpp              # Application entry point
│   ├── wifi/
│   │   └── wifi_manager.cpp  # WiFi module implementation
│   ├── display/
│   │   └── display_manager.cpp
│   ├── signalk/
│   │   └── signalk_client.cpp
│   ├── instrument_data.cpp   # SignalK → UI binding
│   ├── ui/                   # EEZ Studio generated UI
│   └── user/                 # Custom screen extensions
├── docs/
│   ├── overview.md           # Documentation index
│   ├── design/               # Technical design documents
│   ├── plans/                # Phase implementation plans
│   └── adr/                  # Architecture Decision Records
├── platformio.ini            # PlatformIO build configuration
└── README.md                 # This file
```

## Quick Start

### Prerequisites

- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- ESP32-S3-DevKitC-1 connected via USB
- OpenPlotter/SignalK server running on the network

### Configuration

Edit `include/config.h`:

```cpp
// WiFi credentials
#define WIFI_SSID "OpenPlotter"
#define WIFI_PASSWORD "your-password"

// SignalK server
#define SIGNALK_HOST "10.42.0.1"
#define SIGNALK_PORT 3000
```

### Build & Upload

```bash
cd TikiRemote
pio run -t upload
pio device monitor
```

## Development Phases

| Phase | Description | Status |
|-------|-------------|--------|
| 1 | WiFi connection test | ✅ Complete |
| 2 | WiFi stability + reconnection | ✅ Complete |
| 3 | Modular architecture + Git | ✅ Complete |
| 4 | E-paper display + LVGL | ✅ Complete |
| 5 | SignalK WebSocket client | ✅ Complete |
| 6 | EEZ UI integration | ✅ Complete |
| 7 | Extended display (depth, COG, HDG) | ✅ Complete |

See `docs/plans/` for detailed phase documentation.

## Architecture

### Data Flow

```
SignalK Server → WebSocket → SignalKClient → InstrumentData → LVGL UI → E-Paper
```

See [SignalK to Display Dataflow](docs/design/signalk-to-display-dataflow.md) for detailed documentation.

### Key Design Decisions

- **BSSID-locked WiFi** for faster, more reliable connections
- **Manual reconnection** (no auto-reconnect) with exponential backoff
- **Thread-safe data** using FreeRTOS semaphores
- **Partial display updates** for efficient e-paper refresh

See `docs/adr/` for Architecture Decision Records.

## Dependencies

| Library | Version | Purpose |
|---------|---------|---------|
| [LVGL](https://lvgl.io/) | 9.2.0 | Graphics library |
| [GxEPD2](https://github.com/ZinggJM/GxEPD2) | 1.5.9 | E-paper driver |
| [ArduinoJson](https://arduinojson.org/) | 7.0.0 | JSON parsing |
| ESP32 Arduino | 3.x | Framework |

## Serial Output

The device outputs structured logs at 115200 baud:

```
[WiFi][00008615] CONNECT_SUCCESS duration=517ms rssi=-42 ip=10.42.0.240
[SIGNALK] State: CONNECTED - Connected to SignalK server
[INSTRUMENTS] AWS: 12.5 kt, AWA: 45°, SOG: 5.2 kt, COG: 180°, HDG: 175°, Depth: 8.3 m
[APP] Uptime: 120 s, Heap: 204436/198968, WiFi: OK, SK: OK, Display: OK
```

## License

This project is for personal use on sailing vessel Dorade.

## Related Projects

- [CrowPanel Weather Display](https://github.com/...) - Original reference implementation
- [SignalK](https://signalk.org/) - Open marine data standard
- [OpenPlotter](https://openplotter.com/) - Raspberry Pi marine platform
