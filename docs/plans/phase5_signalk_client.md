# Phase 5: SignalK WebSocket Client Integration

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

This phase integrates the SignalK WebSocket client to receive marine instrument data from the OpenPlotter server. SignalK is an open data format for marine electronics that provides real-time vessel data via WebSocket streams.

### Goals
1. Integrate SignalK WebSocket client for marine data
2. Handle connection management with automatic reconnection
3. Parse and cache instrument data (wind, navigation, depth)
4. Update display with live marine data
5. Maintain thread-safe data access

### Dependencies
- Phase 4: Display Integration (complete)
- ArduinoJson library for JSON parsing
- ESP32 native WebSocket client (`esp_websocket_client.h`)

### Reference Implementation
- `5.79-inch-E-ink-dashboard-with-LVGL-9/include/SignalKWebSocketClient.h`
- Uses ESP32 native WebSocket (not Arduino WebSocket library)
- FreeRTOS semaphores for thread safety

---

## Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                         main.cpp                             │
│  - Initialize SignalKManager                                 │
│  - Register data callbacks                                   │
│  - Update display with instrument data                       │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                     SignalKManager                           │
│  - Connection management                                     │
│  - Subscription handling                                     │
│  - Data parsing and caching                                  │
│  - Reconnection with exponential backoff                     │
└─────────────────────────────────────────────────────────────┘
                              │
                              ▼
┌─────────────────────────────────────────────────────────────┐
│                     InstrumentData                           │
│  - Wind: AWS, AWA, TWS, TWD                                  │
│  - Navigation: SOG, COG, Heading, Position                   │
│  - Depth: Below keel, Below transducer                       │
│  - Thread-safe access via mutex                              │
└─────────────────────────────────────────────────────────────┘
```

---

## Implementation Steps

### Step 1: Add ArduinoJson Library

**File: `platformio.ini`**

Add ArduinoJson to library dependencies:

```ini
lib_deps =
    lvgl/lvgl@^9.2.0
    zinggjm/GxEPD2@^1.5.9
    bblanchon/ArduinoJson@^7.0.0
```

**Verification:**
- Build succeeds with new dependency

**Git Commit:** `Add ArduinoJson library for SignalK message parsing`

---

### Step 2: Update Configuration

**File: `include/config.h`**

Update SignalK configuration section:

```cpp
// ============================================================================
// SignalK Configuration
// ============================================================================

#define SIGNALK_HOST "10.42.0.1"
#define SIGNALK_PORT 3000
#define SIGNALK_PATH "/signalk/v1/stream"

// Connection settings
#define SIGNALK_RECONNECT_DELAY_MS 2000
#define SIGNALK_RECONNECT_MAX_DELAY_MS 30000
#define SIGNALK_MAX_RECONNECT_ATTEMPTS 10
#define SIGNALK_JSON_BUFFER_SIZE 2048

// Subscription settings
#define SIGNALK_SUBSCRIPTION_PERIOD_MS 200
#define SIGNALK_MIN_SUBSCRIPTION_PERIOD_MS 100
#define SIGNALK_DATA_STALE_THRESHOLD_MS 60000

// Feature flags
#define SIGNALK_ENABLE_WIND_DATA 1
#define SIGNALK_ENABLE_NAV_DATA 1
#define SIGNALK_ENABLE_DEPTH_DATA 1
```

**Git Commit:** `Add SignalK configuration constants`

---

### Step 3: Create SignalK Client Header

**File: `include/signalk_client.h`**

This is adapted from the reference implementation with our modular patterns:

```cpp
/*
 * OpenRemote SignalK WebSocket Client
 * 
 * Native ESP32 WebSocket client for SignalK marine data
 * Based on: CrowPanel reference implementation
 */

#ifndef SIGNALK_CLIENT_H
#define SIGNALK_CLIENT_H

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <esp_websocket_client.h>
#include <map>
#include <vector>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

// SignalK connection states
enum SignalKState {
    SK_DISCONNECTED = 0,
    SK_CONNECTING,
    SK_CONNECTED,
    SK_RECONNECTING,
    SK_ERROR
};

// SignalK data value structure
struct SignalKValue {
    String path;
    float value;
    String string_value;
    String source;
    unsigned long timestamp;
    bool valid;
    bool is_string;
    
    SignalKValue() : value(0.0f), timestamp(0), valid(false), is_string(false) {}
};

// Instrument data structure (thread-safe)
struct InstrumentData {
    // Wind data
    float aws_knots;        // Apparent wind speed
    float awa_degrees;      // Apparent wind angle
    float tws_knots;        // True wind speed
    float twd_degrees;      // True wind direction
    bool wind_valid;
    
    // Navigation data
    float sog_knots;        // Speed over ground
    float cog_degrees;      // Course over ground
    float heading_degrees;  // Heading
    float latitude;
    float longitude;
    bool nav_valid;
    
    // Depth data
    float depth_meters;     // Depth below keel/transducer
    bool depth_valid;
    
    // Metadata
    unsigned long last_update;
    
    InstrumentData() { reset(); }
    void reset();
};

// Callback types
typedef std::function<void(const String& path, const SignalKValue& value)> SignalKDataCallback;
typedef std::function<void(SignalKState state, const String& message)> SignalKStateCallback;

class SignalKClient {
public:
    SignalKClient();
    ~SignalKClient();
    
    // Initialization
    bool begin();
    void loop();
    
    // Connection management
    bool connect();
    void disconnect();
    bool isConnected() const { return _state == SK_CONNECTED; }
    SignalKState getState() const { return _state; }
    
    // Subscription management
    void addSubscription(const String& path);
    void subscribeToWindData();
    void subscribeToNavigationData();
    void subscribeToDepthData();
    
    // Data access (thread-safe)
    bool getValue(const String& path, SignalKValue& value);
    float getValueAsFloat(const String& path, float default_value = 0.0f);
    const InstrumentData& getInstrumentData();
    
    // Callbacks
    void onDataReceived(SignalKDataCallback cb) { _data_callback = cb; }
    void onStateChange(SignalKStateCallback cb) { _state_callback = cb; }

private:
    // ESP32 WebSocket client
    esp_websocket_client_handle_t _ws_client;
    
    // Connection state
    SignalKState _state;
    unsigned long _last_connection_attempt;
    unsigned long _reconnect_delay;
    int _connection_attempts;
    
    // Data management
    std::map<String, SignalKValue> _cached_values;
    std::vector<String> _subscribed_paths;
    InstrumentData _instrument_data;
    
    // Thread safety
    SemaphoreHandle_t _data_mutex;
    
    // Callbacks
    SignalKDataCallback _data_callback;
    SignalKStateCallback _state_callback;
    
    // Internal methods
    void _setState(SignalKState new_state, const String& message);
    void _handleWebSocketEvent(int32_t event_id, void* event_data);
    void _handleMessage(const String& message);
    void _processDeltaMessage(const JsonDocument& doc);
    void _storeValue(const String& path, float value, const String& source);
    void _storeStringValue(const String& path, const String& value, const String& source);
    void _sendSubscription();
    void _handleReconnection();
    void _checkDataStaleness();
    void _invalidateAllData();
    void _updateInstrumentData(const String& path, float value);
    
    // Static event handler
    static void _staticEventHandler(void* handler_args, esp_event_base_t base, 
                                    int32_t event_id, void* event_data);
    static SignalKClient* _instance;
};

// Marine data conversion utilities
class MarineDataUtils {
public:
    static float msToKnots(float ms) { return ms * 1.94384f; }
    static float knotsToMs(float knots) { return knots / 1.94384f; }
    static float radToDegrees(float rad) { return rad * 180.0f / PI; }
    static float degreesToRad(float deg) { return deg * PI / 180.0f; }
    static float normalizeAngle(float angle);
};

// Global instance
extern SignalKClient signalkClient;

#endif // SIGNALK_CLIENT_H
```

**Git Commit:** `Add SignalK client header with data structures`

---

### Step 4: Create SignalK Client Implementation

**File: `src/signalk/signalk_client.cpp`**

Implement the SignalK client:

```cpp
/*
 * OpenRemote SignalK Client Implementation
 * 
 * WebSocket client for SignalK marine data server
 */

#include "signalk_client.h"

// Global instance
SignalKClient signalkClient;
SignalKClient* SignalKClient::_instance = nullptr;

// ============================================================================
// InstrumentData
// ============================================================================

void InstrumentData::reset() {
    aws_knots = 0.0f;
    awa_degrees = 0.0f;
    tws_knots = 0.0f;
    twd_degrees = 0.0f;
    wind_valid = false;
    
    sog_knots = 0.0f;
    cog_degrees = 0.0f;
    heading_degrees = 0.0f;
    latitude = 0.0f;
    longitude = 0.0f;
    nav_valid = false;
    
    depth_meters = 0.0f;
    depth_valid = false;
    
    last_update = 0;
}

// ============================================================================
// MarineDataUtils
// ============================================================================

float MarineDataUtils::normalizeAngle(float angle) {
    while (angle < 0) angle += 360.0f;
    while (angle >= 360.0f) angle -= 360.0f;
    return angle;
}

// ============================================================================
// SignalKClient Constructor/Destructor
// ============================================================================

SignalKClient::SignalKClient()
    : _ws_client(nullptr)
    , _state(SK_DISCONNECTED)
    , _last_connection_attempt(0)
    , _reconnect_delay(SIGNALK_RECONNECT_DELAY_MS)
    , _connection_attempts(0)
    , _data_callback(nullptr)
    , _state_callback(nullptr)
{
    _instance = this;
    _data_mutex = xSemaphoreCreateMutex();
    
    if (_data_mutex == nullptr) {
        Serial.println("[SIGNALK] ERROR: Failed to create mutex!");
    }
}

SignalKClient::~SignalKClient() {
    disconnect();
    if (_data_mutex != nullptr) {
        vSemaphoreDelete(_data_mutex);
    }
    _instance = nullptr;
}

// ============================================================================
// Initialization
// ============================================================================

bool SignalKClient::begin() {
    Serial.println("[SIGNALK] Initializing SignalK client...");
    Serial.printf("[SIGNALK] Server: %s:%d%s\n", SIGNALK_HOST, SIGNALK_PORT, SIGNALK_PATH);
    
    // Add default subscriptions
#if SIGNALK_ENABLE_WIND_DATA
    subscribeToWindData();
#endif
#if SIGNALK_ENABLE_NAV_DATA
    subscribeToNavigationData();
#endif
#if SIGNALK_ENABLE_DEPTH_DATA
    subscribeToDepthData();
#endif
    
    Serial.printf("[SIGNALK] %d paths subscribed\n", _subscribed_paths.size());
    return true;
}

// ============================================================================
// Connection Management
// ============================================================================

bool SignalKClient::connect() {
    if (_state == SK_CONNECTED) return true;
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[SIGNALK] Cannot connect - WiFi not available");
        return false;
    }
    
    _setState(SK_CONNECTING, "Connecting...");
    
    // Build WebSocket URL
    String url = "ws://" + String(SIGNALK_HOST) + ":" + String(SIGNALK_PORT) + String(SIGNALK_PATH);
    
    // Configure WebSocket client
    esp_websocket_client_config_t config = {};
    config.uri = url.c_str();
    config.disable_auto_reconnect = true; // We handle reconnection
    
    // Create client
    _ws_client = esp_websocket_client_init(&config);
    if (_ws_client == nullptr) {
        Serial.println("[SIGNALK] ERROR: Failed to create WebSocket client");
        _setState(SK_ERROR, "Client creation failed");
        return false;
    }
    
    // Register event handler
    esp_websocket_register_events(_ws_client, WEBSOCKET_EVENT_ANY, _staticEventHandler, this);
    
    // Start connection
    esp_err_t err = esp_websocket_client_start(_ws_client);
    if (err != ESP_OK) {
        Serial.printf("[SIGNALK] ERROR: Connection failed: %s\n", esp_err_to_name(err));
        esp_websocket_client_destroy(_ws_client);
        _ws_client = nullptr;
        _setState(SK_ERROR, "Connection start failed");
        return false;
    }
    
    _last_connection_attempt = millis();
    _connection_attempts++;
    
    Serial.println("[SIGNALK] Connection attempt initiated");
    return true;
}

void SignalKClient::disconnect() {
    if (_state != SK_DISCONNECTED && _ws_client != nullptr) {
        Serial.println("[SIGNALK] Disconnecting...");
        
        esp_websocket_client_stop(_ws_client);
        esp_websocket_client_destroy(_ws_client);
        _ws_client = nullptr;
        
        _state = SK_DISCONNECTED;
        _connection_attempts = 0;
        _reconnect_delay = SIGNALK_RECONNECT_DELAY_MS;
        
        _invalidateAllData();
        Serial.println("[SIGNALK] Disconnected");
    }
}

// ============================================================================
// Main Loop
// ============================================================================

void SignalKClient::loop() {
    _handleReconnection();
    _checkDataStaleness();
}

// ... (continue with remaining implementation)
```

**Note:** Full implementation follows the reference with:
- WebSocket event handling
- JSON message parsing
- Delta message processing
- Data caching with mutex protection
- Automatic reconnection with exponential backoff

**Git Commit:** `Add SignalK client implementation`

---

### Step 5: Integrate with Main Application

**File: `src/main.cpp`**

Update main.cpp to use SignalK client:

```cpp
#include "signalk_client.h"

// Add SignalK callbacks
void onSignalKData(const String& path, const SignalKValue& value) {
    // Data received - update display if needed
    Serial.printf("[SK] %s = %.2f\n", path.c_str(), value.value);
}

void onSignalKStateChange(SignalKState state, const String& message) {
    const char* state_names[] = {"DISCONNECTED", "CONNECTING", "CONNECTED", "RECONNECTING", "ERROR"};
    Serial.printf("[SK] State: %s - %s\n", state_names[state], message.c_str());
}

void setup() {
    // ... existing setup ...
    
    // Initialize SignalK client (after WiFi)
    Serial.println("[INIT] Starting SignalK client...");
    signalkClient.onDataReceived(onSignalKData);
    signalkClient.onStateChange(onSignalKStateChange);
    signalkClient.begin();
    
    // Connect to SignalK server
    if (wifiManager.isConnected()) {
        signalkClient.connect();
    }
}

void loop() {
    // ... existing loop ...
    
    // Handle SignalK
    signalkClient.loop();
    
    // Auto-connect when WiFi becomes available
    if (wifiManager.isConnected() && !signalkClient.isConnected()) {
        static unsigned long last_sk_attempt = 0;
        if (millis() - last_sk_attempt > 5000) {
            signalkClient.connect();
            last_sk_attempt = millis();
        }
    }
}
```

**Git Commit:** `Integrate SignalK client into main application`

---

### Step 6: Update Display with Marine Data

**File: `src/display/display_manager.cpp`**

Add method to update display with instrument data:

```cpp
void DisplayManager::updateInstrumentDisplay(const InstrumentData& data) {
    if (!isReady()) return;
    
    // Get or create labels for instrument data
    // This will be expanded in Phase 6 for full UI
    
    // For now, update the test screen with live data
    char info_text[128];
    
    if (data.wind_valid) {
        snprintf(info_text, sizeof(info_text), 
                "AWS: %.1f kt  AWA: %.0f°", 
                data.aws_knots, data.awa_degrees);
        // Update wind label
    }
    
    if (data.nav_valid) {
        snprintf(info_text, sizeof(info_text),
                "SOG: %.1f kt  COG: %.0f°",
                data.sog_knots, data.cog_degrees);
        // Update nav label
    }
}
```

**Git Commit:** `Add instrument data display method`

---

### Step 7: Build and Test

**Build:**
```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Upload:**
```powershell
pio run -t upload -e esp32-s3-devkitc-1
```

**Monitor:**
```powershell
pio device monitor -e esp32-s3-devkitc-1
```

**Expected Output:**
```
========================================
  OpenRemote - Marine Instrument Display
  Phase 5: SignalK Integration
========================================

[INIT] Starting display manager...
[DISPLAY] Display ready!

[INIT] Starting WiFi manager...
✓ WiFi Connected
  IP: 10.42.0.240

[INIT] Starting SignalK client...
[SIGNALK] Server: 10.42.0.1:3000/signalk/v1/stream
[SIGNALK] 12 paths subscribed
[SK] State: CONNECTING - Connecting...
[SK] State: CONNECTED - Connected to Signal K server
[SIGNALK] Subscription sent successfully

[SK] environment.wind.speedApparent = 5.23
[SK] environment.wind.angleApparent = 45.00
[SK] navigation.speedOverGround = 4.56
...
```

**Git Commit:** `Phase 5 Complete: SignalK WebSocket client integration`

**Git Tag:** `v0.5.0`

---

## Verification Checklist

### Connection Tests
- [ ] Connects to SignalK server when WiFi is available
- [ ] Handles connection failure gracefully
- [ ] Reconnects automatically after disconnect
- [ ] Exponential backoff works correctly
- [ ] Maximum reconnection attempts enforced

### Data Tests
- [ ] Receives wind data (AWS, AWA, TWS, TWD)
- [ ] Receives navigation data (SOG, COG, heading)
- [ ] Receives depth data
- [ ] Data values are correctly converted (m/s → knots, rad → degrees)
- [ ] Stale data is marked invalid after timeout

### Integration Tests
- [ ] Works with WiFi reconnection
- [ ] Display updates with live data
- [ ] Memory stable over time (no leaks)
- [ ] Thread-safe data access

---

## SignalK Data Paths Reference

### Wind Data
| Path | Unit | Description |
|------|------|-------------|
| `environment.wind.speedApparent` | m/s | Apparent wind speed |
| `environment.wind.angleApparent` | rad | Apparent wind angle |
| `environment.wind.speedTrue` | m/s | True wind speed |
| `environment.wind.directionTrue` | rad | True wind direction |

### Navigation Data
| Path | Unit | Description |
|------|------|-------------|
| `navigation.speedOverGround` | m/s | Speed over ground |
| `navigation.courseOverGroundTrue` | rad | Course over ground |
| `navigation.headingTrue` | rad | True heading |
| `navigation.position.latitude` | deg | Latitude |
| `navigation.position.longitude` | deg | Longitude |

### Depth Data
| Path | Unit | Description |
|------|------|-------------|
| `environment.depth.belowKeel` | m | Depth below keel |
| `environment.depth.belowTransducer` | m | Depth below transducer |

---

## Troubleshooting

### Connection Issues
1. **Cannot connect to server**
   - Verify OpenPlotter is running SignalK
   - Check SIGNALK_HOST and SIGNALK_PORT in config
   - Test with browser: `http://10.42.0.1:3000/signalk`

2. **Connection drops frequently**
   - Check WiFi signal strength
   - Increase SIGNALK_RECONNECT_MAX_DELAY_MS
   - Monitor OpenPlotter logs

### Data Issues
1. **No data received**
   - Verify subscriptions are sent
   - Check SignalK server has data sources
   - Enable DEBUG_SIGNALK for verbose logging

2. **Stale data**
   - Data source may be offline
   - Increase SIGNALK_DATA_STALE_THRESHOLD_MS

---

## Files Created/Modified

### New Files
- `include/signalk_client.h` - SignalK client header
- `src/signalk/signalk_client.cpp` - SignalK client implementation

### Modified Files
- `platformio.ini` - Add ArduinoJson dependency
- `include/config.h` - Add SignalK configuration
- `src/main.cpp` - Integrate SignalK client
- `src/display/display_manager.cpp` - Add instrument display method
- `include/display_manager.h` - Add instrument display declaration

---

## Resource Estimates

### Memory
- Additional RAM: ~8-12 KB (JSON buffers, cached values, mutex)
- Additional Flash: ~20-30 KB (ArduinoJson, WebSocket code)

### Timing
- WebSocket event processing: < 1ms
- JSON parsing: ~2-5ms per message
- Data callback: < 1ms

---

## Next Phase

**Phase 6: Marine Instrument UI**
- Create instrument panel layout
- Wind rose/compass display
- Digital readouts for SOG, COG, depth
- Data validity indicators
