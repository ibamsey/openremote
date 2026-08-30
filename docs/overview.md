# OpenRemote Documentation Overview

This document provides an index to all project documentation.

## Quick Links

| Document | Purpose |
|----------|---------|
| [README.md](../README.md) | Project introduction and quick start |
| [OpenPlotter True Wind Setup](openplotter_true_wind_setup.md) | Derived Data plugin, TWD/TWS paths, sksim testing |
| [NASA Wind Simulator](../nasa-wind-simulator/README.md) | Bench MWV emulator, wind debug protocol, fixtures from boat logs |
| [Wind post-boot ingest stall](wind_post_boot_ingest_stall.md) | RCA + `PRESERIALCOMMAND` fix for intermittent wind after Pi reboot |
| [Wind Health Monitoring](wind_health_monitoring.md) | Boot audit, runtime monitor, diagnosis playbook |
| [OpenPlotter SOG Statistics](openplotter_sog_statistics.md) | SOG MAX/AVG, speed-wind-averaging plugin paths |
| [Coding Standards](coding_standards.md) | Code style, file headers, and conventions |
| [config.h](../include/config.h) | Configuration reference |
| [WiFi Client Guide](wifi_client_guide.md) | ESP32 WiFi configuration and troubleshooting |
| [RTL8811AU Driver Guide](rtl8811au_driver_guide.md) | USB WiFi adapter driver installation and build process |
| [EEZ Widget Binding Guide](eez_widget_binding_guide.md) | Step-by-step guide for adding SignalK widgets |
| [Hardware Guide](hardware/hardware.md) | Hardware specifications and display details |

---

## Design Documentation

Technical design documents explaining how the system works.

### [SignalK to Display Dataflow](design/signalk-to-display-dataflow.md)

Complete trace of how marine data flows from the SignalK server to the e-paper display:

- WebSocket connection and JSON parsing
- Unit conversion (m/s → knots, radians → degrees)
- Thread-safe data storage
- LVGL UI element updates
- Code snippets with line references

### [DateTime Troubleshooting](datetime-troubleshooting.md)

Guide for diagnosing and fixing datetime display issues:

- DateTime data flow (ISO 8601 → BST formatted strings)
- Common causes of time display freezing
- Debug log messages and their meanings
- Mutex timeout troubleshooting

---

## Architecture Decision Records (ADRs)

Records of significant architectural decisions and their rationale.

### [ADR-001: WiFi Connection Strategy](adr/001-wifi-connection-strategy.md)

Explains the WiFi design choices:

- Why auto-reconnect is disabled
- BSSID-locked connections for speed
- NVS clearing on startup
- Exponential backoff reconnection
- Metrics tracking for reliability verification

---

## OpenPlotter Configuration

### [WiFi Client Guide](wifi_client_guide.md)

ESP32 WiFi configuration, connection behavior, and timing considerations:
- ESP32 WiFi limitations and requirements
- OpenPlotter AP configuration
- Connection troubleshooting
- WiFi stability best practices

### [RTL8811AU Driver Guide](rtl8811au_driver_guide.md)

Complete guide for USB WiFi adapter driver installation:
- Driver build process and DKMS configuration
- Installation and verification procedures
- Troubleshooting common issues
- Maintenance after kernel updates
- Rollback procedures

### [OpenPlotter Scripts](../openplotter/README.md)

Helper scripts for OpenPlotter WiFi configuration:
- ESP32-compatible AP setup
- Boot configuration scripts
- Driver installation and management
- WiFi debugging tools

### [True Wind Setup](openplotter_true_wind_setup.md)

SignalK Derived Data plugin configuration for TWD/TWS:
- `groundWind` calculator (GPS SOG + IMU heading + apparent wind)
- sksim bench testing and source-priority pitfalls
- ESP32 bindings for `environment.wind.speedOverGround`
- Plugin admin UI and troubleshooting

### [SOG Statistics Setup](openplotter_sog_statistics.md)

SignalK speed-wind-averaging plugin for SOG MAX/AVG:
- `navigation.speedPeriodMax` and `navigation.speedPeriodAverage` paths
- Why `navigation.speedMax` / `speedAverage` do not work on this server
- 20-second averaging period and verification commands

---

## Phase Plans

Detailed implementation plans for each development phase.

| Phase | Document | Description |
|-------|----------|-------------|
| 1 | [phase1_wifi_test.md](plans/phase1_wifi_test.md) | Initial WiFi connection test |
| 2 | [phase2_wifi_stability.md](plans/phase2_wifi_stability.md) | Reconnection logic and stress testing |
| 3 | [phase3_app_structure.md](plans/phase3_app_structure.md) | Modular architecture and Git setup |
| 4 | [phase4_display_integration.md](plans/phase4_display_integration.md) | E-paper display and LVGL integration |
| 5 | [phase5_signalk_client.md](plans/phase5_signalk_client.md) | SignalK WebSocket client |
| 6 | [phase6_marine_ui.md](plans/phase6_marine_ui.md) | EEZ-generated UI integration |
| 7 | [phase7_extended_display.md](plans/phase7_extended_display.md) | Depth, COG, heading display |

### Phase Test Results

- [phase1_test_results.md](plans/phase1_test_results.md) - WiFi stress test outcomes

---

## Code Modules

### WiFi Manager (`src/wifi/wifi_manager.cpp`)

Handles all WiFi connectivity:

- Network scanning and BSSID capture
- Connection with timeout handling
- Automatic reconnection state machine
- Metrics tracking and stress testing
- Event-driven status callbacks
- **Zombie WiFi detection** (`checkGatewayReachable()`)
- **Force reconnect** for stuck connections (`forceReconnect()`)

**Header:** `include/wifi_manager.h`

### Display Manager (`src/display/display_manager.cpp`)

E-paper display and LVGL integration:

- GxEPD2 driver initialization
- LVGL display buffer management
- Partial update support
- Power management

**Header:** `include/display_manager.h`

### SignalK Client (`src/signalk/signalk_client.cpp`)

WebSocket client for SignalK server:

- Native ESP32 WebSocket implementation
- JSON delta message parsing
- Path subscription management
- Thread-safe data caching
- **WebSocket ping/pong keepalive** (10 second heartbeat)
- **Connection health monitoring** (30 second data timeout)
- **Automatic reconnection** with exponential backoff
- **Zombie WiFi detection** (gateway reachability check after failures)
- **UI connection status overlay** (deferred updates for LVGL thread safety)

**Header:** `include/signalk_client.h`

### Instrument Data (`src/instrument_data.cpp`)

SignalK data processing and UI binding:

- Unit conversion (SI → nautical) via `MarineUnits` namespace
- Mutex-protected data storage
- LVGL element updates via metadata binding system
- Data staleness detection
- Consolidated mutex usage (single acquisition per update cycle)

**Header:** `include/instrument_data.h`

**Related:**
- `src/user/signalk_bindings.cpp` - Metadata-driven widget binding system
- `include/user/widget_getters.h` - Widget getter function declarations
- `include/user/signalk_conversions.h` - Conversion function declarations

### UI Screens (`src/ui/`)

EEZ Studio-generated LVGL screens:

- `screens.c` / `screens.h` - Screen layout and objects
- `fonts.h` - Custom Oswald fonts
- `styles.c` / `styles.h` - UI styling

### Screen Extensions (`src/user/`)

Custom UI modifications:

- `screen_extensions.c` - Wind angle pointers, connection status overlay
- `screen_extensions.h` - Extension API
- `widget_getters.cpp` - Widget getter functions (abstraction layer for EEZ widgets)
- `widget_getters.h` - Widget getter declarations
- `signalk_bindings.cpp` - Metadata-driven SignalK widget binding system
- `signalk_conversions.cpp` - Unit conversion functions
- `signalk_conversions.h` - Conversion function declarations

**Connection Status Overlay Functions:**
- `show_connection_lost_overlay(message)` - Display overlay with custom message
- `hide_connection_lost_overlay()` - Hide overlay when connected
- `is_connection_overlay_visible()` - Check overlay state

**Widget Binding System:**
- Automatic SignalK path subscriptions from metadata table
- Centralized unit conversions via `MarineUnits` namespace
- Thread-safe data storage with mutex protection
- See [EEZ Widget Binding Guide](eez_widget_binding_guide.md) for details

---

## Configuration

### Main Configuration (`include/config.h`)

All runtime configuration in one place:

```cpp
// WiFi
#define WIFI_SSID "OpenPlotter"
#define WIFI_PASSWORD "..."
#define WIFI_HOSTNAME "OpenRemote"

// SignalK
#define SIGNALK_HOST "10.42.0.1"
#define SIGNALK_PORT 3000

// Display
#define DISPLAY_WIDTH 792
#define DISPLAY_HEIGHT 272

// Debug flags
#define DEBUG_WIFI 1
#define DEBUG_SIGNALK 1
```

### LVGL Configuration (`include/lv_conf.h`)

LVGL library settings:

- Color depth: 1-bit (monochrome)
- Memory: PSRAM allocation
- Rendering: Partial updates
- Fonts: Built-in + custom

### PlatformIO (`platformio.ini`)

Build configuration:

- Platform: ESP32-S3
- Framework: Arduino
- Libraries: LVGL, GxEPD2, ArduinoJson

---

## Debugging

### Serial Output

Connect at 115200 baud. Key prefixes:

| Prefix | Module |
|--------|--------|
| `[WiFi]` | WiFi manager events |
| `[SIGNALK]` | SignalK client |
| `[DISPLAY]` | Display manager |
| `[INSTRUMENTS]` | Data updates |
| `[DATETIME]` | DateTime parsing and UI updates |
| `[APP]` | Application status |
| `[SK]` | Raw SignalK values |

### Enabling Debug Output

In `config.h`:

```cpp
#define DEBUG_WIFI 1         // WiFi events (production useful)
#define DEBUG_SIGNALK 1      // SignalK data (production useful)
#define DEBUG_DISPLAY 1      // Display manager events
#define DEBUG_BUTTONS 0      // Button state polling (dev only)
#define DEBUG_INSTRUMENTS 0  // Instrument data verbose logging (dev only)
```

**Note:** `DEBUG_BUTTONS` and `DEBUG_INSTRUMENTS` are disabled by default to reduce CPU load in production. Enable only for development/debugging.

### Stress Testing

Enable in `config.h`:

```cpp
#define ENABLE_WIFI_STRESS_TEST 1
#define WIFI_STRESS_TEST_CYCLES 10
```

---

## Version History

| Version | Phase | Date | Description |
|---------|-------|------|-------------|
| v0.3.0 | 3 | 2026-01-20 | Modular architecture |
| v0.4.0 | 4 | 2026-01-20 | Display integration |
| v0.5.0 | 5 | 2026-01-20 | SignalK client |
| v0.6.0 | 6 | 2026-01-20 | EEZ UI integration |
| v0.7.0 | 7 | 2026-01-20 | Extended display |
| v0.7.1 | 7+ | 2026-02-06 | Code review improvements: SignalK client fixes, metadata binding headers, consolidated conversions, DEBUG flags |

**Recent Improvements (2026-02-06):**
- Fixed SignalK client watchdog timeout in connection health checks
- Removed duplicate data processing paths
- Created `widget_getters.h` and `signalk_conversions.h` headers
- Consolidated unit conversions to single `MarineUnits` namespace
- Added DEBUG flags for dev-only logging
- Updated widget binding guide with special cases documentation

View with: `git tag` or `git log --oneline`
