# OpenRemote Tests

This directory is intended for PlatformIO Test Runner and project tests.

## Test Types

### WiFi Stress Test

Built into the firmware, enabled via `config.h`:

```cpp
#define ENABLE_WIFI_STRESS_TEST 1
#define WIFI_STRESS_TEST_CYCLES 10
```

Runs automatically on boot:
- Connects and disconnects multiple times
- Measures connection success rate
- Tracks timing metrics
- Requires >95% success rate to pass

### Manual Testing

Currently, testing is performed manually by:
1. Building and uploading firmware
2. Monitoring serial output
3. Verifying display updates
4. Checking SignalK data reception

## Test Results

See [Phase 1 Test Results](../docs/plans/phase1_test_results.md) for WiFi stress test outcomes.

## Future Test Plans

- Unit tests for `MarineUnits` conversion functions
- Mock SignalK server for integration testing
- Display screenshot comparison tests

## Running Tests

```bash
# Build and upload
pio run -t upload

# Monitor output
pio device monitor

# With stress test enabled, watch for:
# ============ TEST RESULT ============
# PASSED - Success rate: 100.0% (target: >= 95%)
# =====================================
```
