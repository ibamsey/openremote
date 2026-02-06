# OpenRemote

A standalone marine instrument display for sailing vessels, built on ESP32-S3 with a 5.79" e-paper screen. Connects to [SignalK](https://signalk.org/) via WebSocket to display real-time navigation data.

![OpenRemote Display](docs/hardware/openremote.jpg)

## Features

- **Real-time marine data** from SignalK server
- **E-paper display** (792×272, 1-bit) for sunlight readability and low power
- **WiFi connectivity** with automatic reconnection and BSSID locking
- **LVGL 9 UI** with EEZ Studio-generated screens
- **Thread-safe** data handling with FreeRTOS

## Hardware Requirements

| Component | Model |
|-----------|-------|
| MCU | ESP32-S3-DevKitC-1 (8MB Flash, 8MB PSRAM) |
| Display | CrowPanel 5.79" E-Paper (GDEY0579T93) |
| Server | OpenPlotter (Raspberry Pi) running SignalK |

## Quick Start

### Prerequisites

- [PlatformIO](https://platformio.org/) (VS Code extension or CLI)
- ESP32-S3-DevKitC-1 connected via USB
- OpenPlotter/SignalK server running on the network
- **[EEZ Studio](https://www.envox.com/eez/eez-studio/)** (optional, only needed for UI editing)

### Installation

1. Clone the repository:
   ```bash
   git clone https://github.com/ibamsey/openremote.git
   cd openremote
   ```

2. Configure WiFi and SignalK settings in `include/config.h`:
   ```cpp
   #define WIFI_SSID "OpenPlotter"
   #define WIFI_PASSWORD "your-password"  // ⚠️ CHANGE from default "12345678"!
   #define SIGNALK_HOST "10.42.0.1"
   #define SIGNALK_PORT 3000
   ```
   
   **⚠️ Security Warning:** The default WiFi password is "12345678" and MUST be changed before deployment. This is a development default only.

3. Build and upload:
   ```bash
   pio run -e esp32-s3-devkitc-1 -t upload
   ```

4. Monitor serial output:
   ```bash
   pio device monitor -e esp32-s3-devkitc-1
   ```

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

## Documentation

- **[Overview](docs/overview.md)** - Complete documentation index
- **[Coding Standards](docs/coding_standards.md)** - Code style and file header requirements
- **[EEZ Widget Binding Guide](docs/eez_widget_binding_guide.md)** - Adding new SignalK widgets
- **[Hardware Guide](docs/hardware/hardware.md)** - Hardware specifications and display details
- **[WiFi Client Guide](docs/wifi_client_guide.md)** - WiFi configuration and troubleshooting
- **[Architecture Decision Records](docs/adr/)** - Design decisions and rationale

## Project Structure

```
OpenRemote/
├── include/          # Header files
├── src/             # Source code
│   ├── wifi/        # WiFi management
│   ├── display/     # Display driver
│   ├── signalk/     # SignalK client
│   ├── ui/          # EEZ Studio generated (DO NOT EDIT)
│   └── user/        # Custom code
├── docs/            # Documentation
├── openplotter/     # OpenPlotter helper scripts
└── platformio.ini   # Build configuration
```

## Dependencies

| Library | Version | Purpose |
|---------|---------|---------|
| [LVGL](https://lvgl.io/) | 9.2.0 | Graphics library |
| [GxEPD2](https://github.com/ZinggJM/GxEPD2) | 1.5.9 | E-paper driver |
| [ArduinoJson](https://arduinojson.org/) | 7.0.0 | JSON parsing |
| ESP32 Arduino | 3.x | Framework |

## UI Development

The user interface is designed and edited using **[EEZ Studio](https://www.envox.com/eez/eez-studio/)**, a visual editor for LVGL-based embedded applications.

### EEZ Studio

- **Project File**: `instrument.eez-project`
- **Generated Code**: `src/ui/` (DO NOT EDIT - regenerated on build)
- **Custom Code**: `src/user/` (preserved across regenerations)

**Important Notes:**
- All UI layout and styling is done in EEZ Studio
- Files in `src/ui/` are automatically generated and will be overwritten
- Custom UI elements (wind dial, connection overlay) are in `src/user/screen_extensions.c`
- See [EEZ Widget Binding Guide](docs/eez_widget_binding_guide.md) for adding new widgets

### Workflow

1. Open `instrument.eez-project` in EEZ Studio
2. Design/edit UI layout visually
3. Build/Export to generate `src/ui/` files
4. Custom code in `src/user/` remains unchanged
5. Build firmware with PlatformIO

## Contributing

Please read [CONTRIBUTING.md](CONTRIBUTING.md) for guidelines on how to contribute to this project.

Key points:
- Follow the [Coding Standards](docs/coding_standards.md)
- Never edit files in `src/ui/` (EEZ Studio generated)
- Use the metadata binding system for adding new widgets
- Ensure thread safety for all shared data access

## License

This project is licensed under the GNU General Public License v3.0 - see the [LICENSE](LICENSE) file for details.

Third-party library licenses are documented in [THIRD_PARTY_LICENSES.md](THIRD_PARTY_LICENSES.md).

## Changelog

See [CHANGELOG.md](CHANGELOG.md) for a detailed list of changes and version history.

## Troubleshooting

Common issues and solutions:

- **WiFi connection failures**: See [WiFi Client Guide](docs/wifi_client_guide.md) for detailed troubleshooting
- **Display not updating**: Check serial output for display errors, verify LVGL initialization
- **SignalK not connecting**: Verify SignalK server is running, check network connectivity, see [SignalK to Display Dataflow](docs/design/signalk-to-display-dataflow.md)
- **DateTime display issues**: See [DateTime Troubleshooting Guide](docs/datetime-troubleshooting.md)

For more detailed information, see the [Documentation Overview](docs/overview.md).

## Related Projects

- [SignalK](https://signalk.org/) - Open marine data standard
- [OpenPlotter](https://openplotter.com/) - Raspberry Pi marine platform
