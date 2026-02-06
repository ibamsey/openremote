# ADR-001: WiFi Connection Strategy

**Status:** Accepted  
**Date:** 2026-01-20  
**Deciders:** Ian  
**Phase:** Phase 2-3

## Context

The ESP32-S3 needs to maintain a reliable WiFi connection to the OpenPlotter access point (Raspberry Pi) for receiving SignalK data. Initial testing revealed several challenges:

1. **Connection failures** - Intermittent failures during initial connection
2. **AUTH_EXPIRE errors** - Access point occasionally rejects connections
3. **Slow connections** - Standard WiFi.begin() can take 10+ seconds
4. **Automatic reconnect issues** - ESP32's auto-reconnect is unreliable

The marine environment adds constraints:
- Must work reliably without user intervention
- Network topology is fixed (known SSID/BSSID)
- Connection must survive brief interruptions

## Decision

### 1. Disable Auto-Reconnect and Auto-Connect

```cpp
WiFi.setAutoReconnect(false);
WiFi.setAutoConnect(false);
```

**Rationale:** The ESP32's built-in auto-reconnect is unpredictable and can interfere with manual reconnection logic. Disabling these gives full control over the connection state machine.

### 2. BSSID-Locked Connections

```cpp
// Scan to capture BSSID and channel
int n = WiFi.scanNetworks();
for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) == target_ssid) {
        memcpy(_bssid, WiFi.BSSID(i), 6);
        _channel = WiFi.channel(i);
        break;
    }
}

// Connect with BSSID lock
WiFi.begin(ssid, password, _channel, _bssid, true);
```

**Rationale:** 
- Bypasses SSID scanning during connection (faster)
- Eliminates ambiguity if multiple APs share the same SSID
- Typical connection time: ~500ms vs ~3-10s for standard begin()

### 3. NVS Clear on Startup

```cpp
WiFi.disconnect(true, true);  // Second 'true' erases NVS
delay(500);
WiFi.mode(WIFI_OFF);
delay(1000);
WiFi.mode(WIFI_STA);
```

**Rationale:** Stale WiFi credentials or configuration in NVS can prevent connections. A clean start eliminates this class of issues.

### 4. Disable WiFi Sleep

```cpp
WiFi.setSleep(false);
```

**Rationale:** WiFi power saving can cause data reception gaps. Since we're on boat power (not battery), there's no benefit to sleep mode.

### 5. Manual Reconnection with Exponential Backoff

```cpp
// Initial delay: 2 seconds
// Multiplier: 1.5x per failure
// Max delay: 30 seconds
// Max attempts before rescan: 5

_reconnect_delay = min(
    (unsigned long)(_reconnect_delay * 1.5),
    (unsigned long)60000
);
```

**Rationale:**
- Avoids hammering the AP during outages
- Rescanning after max attempts handles AP restarts/channel changes
- Exponential backoff is a standard resilience pattern

### 6. Connection Metrics Tracking

```cpp
struct WiFiMetrics {
    int total_attempts;
    int successful_connections;
    int failed_connections;
    unsigned long total_connect_time;
    // ... etc
};
```

**Rationale:** Metrics enable:
- Stress testing verification (>95% success rate target)
- Identifying degradation over time
- Debugging connection issues in the field

## Alternatives Considered

### A. Use ESP32 Auto-Reconnect

**Rejected because:**
- Unpredictable behavior
- No visibility into reconnection state
- Cannot implement custom backoff
- Cannot track metrics

### B. Standard WiFi.begin() Without BSSID

**Rejected because:**
- Much slower connection times (3-10s vs 500ms)
- Less reliable in multi-AP environments
- Requires scanning at connect time

### C. Static IP Configuration

**Deferred:**
- Current DHCP approach works well
- Static IP would further reduce connection time
- May implement in future if needed

## Consequences

### Positive

- **Reliable connections** - 100% success rate in stress testing (10 cycles)
- **Fast reconnection** - ~500ms typical connect time
- **Full visibility** - Detailed metrics and event logging
- **Predictable behavior** - No hidden auto-reconnect logic

### Negative

- **More code** - Manual state machine vs built-in auto-reconnect
- **Initial scan required** - Adds ~6 seconds to first boot
- **BSSID dependency** - If AP hardware changes, must rescan

### Neutral

- **Memory usage** - Metrics struct adds ~100 bytes
- **CPU usage** - Reconnection handled in main loop (non-blocking)

## Implementation

**Files:**
- `include/wifi_manager.h` - WiFiManager class definition
- `src/wifi/wifi_manager.cpp` - Full implementation
- `include/config.h` - WiFi credentials and timing constants

**Key Configuration (see `include/config.h` for current values):**
```cpp
// config.h
#define WIFI_SSID "OpenPlotter"
#define WIFI_PASSWORD "..."
#define WIFI_HOSTNAME "OpenRemote"
#define WIFI_CONNECT_TIMEOUT_MS 15000
#define WIFI_RECONNECT_DELAY_MS 2000
#define WIFI_RECONNECT_MAX_DELAY_MS 30000
#define WIFI_RECONNECT_BACKOFF_MULTIPLIER 1.5f
#define WIFI_MAX_RECONNECT_ATTEMPTS 5
```

## Verification

Stress test results (10 cycles):
```
Total Attempts:       10
Successful:           10
Failed:               0
Success Rate:         100.0%
Avg Connect Time:     498 ms
Min Connect Time:     456 ms
Max Connect Time:     542 ms
```

## References

- [ESP32 WiFi Best Practices](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-guides/wifi.html)
- Phase 1 Plan: `docs/plans/phase1_wifi_test.md`
- Phase 2 Plan: `docs/plans/phase2_wifi_stability.md`
- Original Reference: `5.79-inch-E-ink-dashboard-with-LVGL-9/docs/wifi.md`
