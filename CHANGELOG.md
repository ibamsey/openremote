# Changelog

All notable changes to OpenRemote will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- [OpenPlotter True Wind Setup](docs/openplotter_true_wind_setup.md) — Derived Data plugin config, sksim testing, source-priority notes, ESP bindings
- SignalK subscription and binding for `environment.wind.speedOverGround` (TWS from `groundWind` calculator)

### Changed
- README instruments table documents TWS paths (`speedOverGround` or `speedTrue`)
- SignalK dataflow and phase docs updated for OpenPlotter true-wind paths
- [OpenPlotter SOG Statistics](docs/openplotter_sog_statistics.md) documents MAX/AVG paths and plugin setup

### Fixed
- SOG MAX/AVG stuck at 0 — bindings pointed at non-existent `navigation.speedMax` / `speedAverage`; now use `navigation.speedPeriodMax` / `speedPeriodAverage` from `signalk-speed-wind-averaging`
- OpenCPN oeSENC charts blank since Friday power loss — root cause: OpenCPN's startup chart-database rebuild runs before plugins load, so a rebuild with an empty `chartlist.dat` indexes zero `*.oesu` charts and then fingerprint-stamps the chart directory so later scans report "No change detected". Recovered by fixing the plugin config (unquoted `installedChartListData`, no bogus `installedKeyFileData`), stripping the `ChartDir1` fingerprint, and running the scan from the running GUI (Options → Charts → Chart Files → Scan Charts and Update Database). o-charts plugin also upgraded 1.2.13 → 2.2.1 to clear shop "error code 5". See `openplotter/README.md`.

## [0.7.1] - 2026-02-06

### Added
- Security warnings for default WiFi password in configuration
- Third-party licenses documentation (THIRD_PARTY_LICENSES.md)
- Contributing guidelines (CONTRIBUTING.md)
- Troubleshooting section in README
- GitHub issue and PR templates
- Historical note to phase plan documents

### Changed
- Updated LICENSE copyright to "Ian Bamsey and contributors"
- Updated all repository URLs to https://github.com/ibamsey/openremote
- Updated repository name in installation instructions
- Enhanced security documentation in config.h and README
- Updated platformio.ini comment to remove outdated phase reference

### Fixed
- SignalK client watchdog timeout in connection health checks
- Removed duplicate data processing paths
- Created widget_getters.h and signalk_conversions.h headers
- Consolidated unit conversions to single MarineUnits namespace
- Added DEBUG flags for dev-only logging

## [0.7.0] - 2026-01-20

### Added
- Extended instrument display with depth, COG, and heading
- Data staleness indicators
- DateTime display with BST conversion
- Battery voltage display
- Connection status overlay

### Changed
- Improved UI layout to utilize full screen space
- Enhanced data validation and error handling

## [0.6.0] - 2026-01-20

### Added
- EEZ Studio UI integration
- Marine instrument UI with wind dial
- Speed Over Ground (SOG) display
- Custom wind widget with marine coordinate system
- Screen extensions for custom UI elements

### Changed
- Migrated from manual UI code to EEZ Studio generated UI
- Improved UI consistency and maintainability

## [0.5.0] - 2026-01-20

### Added
- SignalK WebSocket client
- JSON delta message parsing
- Automatic path subscriptions
- Thread-safe data caching
- Connection health monitoring
- Zombie WiFi detection
- Metadata-driven widget binding system

### Changed
- Improved data handling architecture
- Enhanced error recovery

## [0.4.0] - 2026-01-20

### Added
- E-paper display integration (CrowPanel 5.79")
- LVGL 9 graphics library
- Display manager with partial update support
- Boot console for startup status

### Changed
- Migrated to LVGL-based rendering
- Improved display update efficiency

## [0.3.0] - 2026-01-20

### Added
- Modular architecture
- WiFi manager module
- Display manager module
- SignalK client module
- Instrument data handler module
- Git repository structure

### Changed
- Refactored from monolithic to modular design
- Improved code organization and maintainability

## [0.2.0] - 2026-01-20

### Added
- WiFi stability improvements
- Exponential backoff reconnection
- BSSID-locked connections
- Connection metrics tracking
- Stress testing capabilities

### Changed
- Improved WiFi reliability
- Enhanced connection recovery

## [0.1.0] - 2026-01-20

### Added
- Initial WiFi connection test
- Basic ESP32-S3 setup
- Serial logging infrastructure
- Connection timeout handling

---

[0.7.1]: https://github.com/ibamsey/openremote/compare/v0.7.0...v0.7.1
[0.7.0]: https://github.com/ibamsey/openremote/compare/v0.6.0...v0.7.0
[0.6.0]: https://github.com/ibamsey/openremote/compare/v0.5.0...v0.6.0
[0.5.0]: https://github.com/ibamsey/openremote/compare/v0.4.0...v0.5.0
[0.4.0]: https://github.com/ibamsey/openremote/compare/v0.3.0...v0.4.0
[0.3.0]: https://github.com/ibamsey/openremote/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/ibamsey/openremote/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/ibamsey/openremote/releases/tag/v0.1.0
