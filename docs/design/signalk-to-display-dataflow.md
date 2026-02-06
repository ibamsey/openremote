# SignalK to Display Data Flow

This document details how marine instrument data flows from the SignalK server to the e-paper display in the OpenRemote application.

## Overview

```
┌─────────────────┐     ┌──────────────────┐     ┌────────────────────┐     ┌─────────────────┐
│   SignalK       │     │   SignalKClient  │     │  InstrumentData    │     │   LVGL UI       │
│   Server        │────▶│   (WebSocket)    │────▶│  Handler           │────▶│   (screens.h)   │
│   (OpenPlotter) │     │                  │     │                    │     │                 │
└─────────────────┘     └──────────────────┘     └────────────────────┘     └─────────────────┘
     JSON delta              Callback                Unit conversion           lv_label_set_text()
     messages                invocation              + storage
```

## Data Flow Steps

### Step 1: SignalK Server Sends Delta Message

The SignalK server (running on OpenPlotter at `10.42.0.1:3000`) sends JSON delta messages over WebSocket:

```json
{
  "updates": [{
    "source": {"label": "openplotter-sdr-ais"},
    "values": [{
      "path": "environment.wind.speedApparent",
      "value": 9.87
    }]
  }]
}
```

**Key paths subscribed:**
| SignalK Path | Description | Raw Units |
|--------------|-------------|-----------|
| `environment.wind.speedApparent` | Apparent wind speed | m/s |
| `environment.wind.angleApparent` | Apparent wind angle | radians |
| `environment.wind.speedTrue` | True wind speed | m/s |
| `environment.wind.directionTrue` | True wind direction | radians |
| `navigation.speedOverGround` | Speed over ground | m/s |
| `navigation.courseOverGroundTrue` | Course over ground | radians |
| `navigation.headingTrue` | Vessel heading | radians |
| `environment.depth.belowTransducer` | Water depth | meters |

---

### Step 2: WebSocket Event Receives Data

**File:** `src/signalk/signalk_client.cpp`

The ESP32 native WebSocket client receives data and triggers `_handleWebSocketEvent()`:

```cpp
// signalk_client.cpp (lines 279-287)
case WEBSOCKET_EVENT_DATA:
    if (event_data != nullptr) {
        esp_websocket_event_data_t* data = (esp_websocket_event_data_t*)event_data;
        if (data->data_ptr != nullptr && data->data_len > 0) {
            String message((char*)data->data_ptr, data->data_len);
            _handleMessage(message);  // ◀── Parse JSON here
        }
    }
    break;
```

---

### Step 3: JSON Parsing and Delta Processing

**File:** `src/signalk/signalk_client.cpp`

The `_handleMessage()` function parses JSON and extracts values:

```cpp
// signalk_client.cpp (lines 303-319)
void SignalKClient::_handleMessage(const String& message) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, message);
    
    if (error) {
        if (message.length() > 10) {
            Serial.printf("[SIGNALK] JSON parse error: %s\n", error.c_str());
        }
        return;
    }
    
    // Handle SignalK delta messages
    if (doc["updates"].is<JsonArray>()) {
        _processDeltaMessage(doc);  // ◀── Extract path/value pairs
    }
}
```

The `_processDeltaMessage()` function iterates over all values:

```cpp
// signalk_client.cpp (lines 321-363)
void SignalKClient::_processDeltaMessage(JsonDocument& doc) {
    JsonArray updates = doc["updates"].as<JsonArray>();
    
    for (JsonObject update : updates) {
        JsonArray values = update["values"].as<JsonArray>();
        for (JsonObject value_obj : values) {
            String path = value_obj["path"].as<String>();
            JsonVariant value = value_obj["value"];
            
            if (value.is<float>() || value.is<double>() || value.is<int>()) {
                float float_val = value.as<float>();
                _storeValue(path, float_val, source, timestamp);  // Cache value
                _updateInstrumentData(path, float_val);           // Update struct
            }
            // ... handle other types
        }
    }
}
```

---

### Step 4: Store Value and Invoke Callback

**File:** `src/signalk/signalk_client.cpp`

The `_storeValue()` function caches the value and invokes the registered callback:

```cpp
// signalk_client.cpp (lines 369-386)
void SignalKClient::_storeValue(const String& path, float value, 
                                 const String& source, unsigned long timestamp) {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        SignalKValue& cached = _cached_values[path];
        cached.path = path;
        cached.value = value;
        cached.source = source;
        cached.timestamp = timestamp;
        cached.valid = true;
        
        xSemaphoreGive(_data_mutex);
        
        // ◀── CALLBACK INVOCATION
        if (_data_callback) {
            _data_callback(path, cached);  // Notifies InstrumentData handler
        }
    }
}
```

---

### Step 5: Callback Registration in main.cpp

**File:** `src/main.cpp`

The callback is registered during setup:

```cpp
// main.cpp (lines 117-122)
void setup() {
    // ...
    signalkClient.onDataReceived(onSignalKData);  // Register callback
    // ...
}

// main.cpp (lines 93-96)
void onSignalKData(const String& path, const SignalKValue& value) {
    // Route data to instrument handler for UI updates
    instrumentDataHandleSignalK(path, value);  // ◀── Forward to handler
}
```

---

### Step 6: Instrument Data Handler Receives Data

**File:** `src/instrument_data.cpp`

The `instrumentDataHandleSignalK()` function converts units and stores data:

```cpp
// instrument_data.cpp (lines 44-113)
void instrumentDataHandleSignalK(const String& path, const SignalKValue& value) {
    if (_data_mutex == nullptr) return;
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _instrument_data.last_update = millis();
        
        // Example: Apparent Wind Speed
        if (path == "environment.wind.speedApparent") {
            _instrument_data.aws_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.wind_valid = true;
        }
        // Example: Speed Over Ground
        else if (path == "navigation.speedOverGround") {
            _instrument_data.sog_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.nav_valid = true;
        }
        // Example: Depth
        else if (path == "environment.depth.belowTransducer") {
            _instrument_data.depth_meters = value.value;  // Already in meters
            _instrument_data.depth_valid = true;
        }
        // ... other paths
        
        xSemaphoreGive(_data_mutex);
    }
}
```

**Unit Conversions Applied:**

```cpp
// instrument_data.h (lines 20-34)
namespace MarineUnits {
    inline float msToKnots(float ms) { return ms * 1.94384f; }
    inline float radToDegrees(float rad) { return rad * 180.0f / 3.14159265359f; }
    inline float normalizeAngle(float angle) {
        while (angle < 0) angle += 360.0f;
        while (angle >= 360.0f) angle -= 360.0f;
        return angle;
    }
}
```

---

### Step 7: Periodic UI Update

**File:** `src/main.cpp`

The main loop periodically calls `instrumentDataUpdateUI()`:

```cpp
// main.cpp (lines 180-186)
void loop() {
    // ... other handling ...
    
    // Periodically update UI with latest instrument data (every 500ms)
    if (display_initialized && signalk_initialized && now - last_ui_update >= 500) {
        last_ui_update = now;
        instrumentDataUpdateUI();  // ◀── Update LVGL elements
    }
}
```

---

### Step 8: Update LVGL UI Elements

**File:** `src/instrument_data.cpp`

The `instrumentDataUpdateUI()` function updates LVGL labels by name:

```cpp
// instrument_data.cpp (lines 119-247)
void instrumentDataUpdateUI() {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        
        // ================================================================
        // AWS (Apparent Wind Speed) → objects.ui_aws
        // ================================================================
        if (_instrument_data.wind_valid) {
            if (objects.ui_aws != nullptr) {
                char aws_str[8];
                snprintf(aws_str, sizeof(aws_str), "%5.1f", _instrument_data.aws_knots);
                lv_label_set_text(objects.ui_aws, aws_str);  // ◀── UPDATE
            }
        }
        
        // ================================================================
        // SOG (Speed Over Ground) → objects.ui_sog
        // ================================================================
        if (_instrument_data.nav_valid) {
            if (objects.ui_sog != nullptr) {
                char sog_str[8];
                snprintf(sog_str, sizeof(sog_str), "%4.1f", _instrument_data.sog_knots);
                lv_label_set_text(objects.ui_sog, sog_str);  // ◀── UPDATE
            }
        }
        
        // ================================================================
        // Depth → objects.ui_depth
        // ================================================================
        if (_instrument_data.depth_valid) {
            if (objects.ui_depth != nullptr) {
                char depth_str[8];
                snprintf(depth_str, sizeof(depth_str), "%5.1f", _instrument_data.depth_meters);
                lv_label_set_text(objects.ui_depth, depth_str);  // ◀── UPDATE
            }
        }
        
        // ================================================================
        // COG (Course Over Ground) → objects.ui_cog
        // ================================================================
        if (_instrument_data.nav_valid) {
            if (objects.ui_cog != nullptr) {
                char cog_str[8];
                snprintf(cog_str, sizeof(cog_str), "%03.0f°", _instrument_data.cog_degrees);
                lv_label_set_text(objects.ui_cog, cog_str);  // ◀── UPDATE
            }
        }
        
        // ================================================================
        // Heading → objects.ui_heading
        // ================================================================
        if (objects.ui_heading != nullptr) {
            char hdg_str[8];
            snprintf(hdg_str, sizeof(hdg_str), "%03.0f°", _instrument_data.heading_degrees);
            lv_label_set_text(objects.ui_heading, hdg_str);  // ◀── UPDATE
        }
        
        xSemaphoreGive(_data_mutex);
    }
}
```

---

## UI Element Mapping

**File:** `src/ui/screens.h`

The `objects` struct holds pointers to all LVGL UI elements:

```cpp
// screens.h (lines 10-29)
typedef struct _objects_t {
    lv_obj_t *main;                   // Main screen container
    lv_obj_t *wind_display_container; // Wind dial container
    lv_obj_t *awd_indicator;          // Outer ring (TWD pointer)
    lv_obj_t *dial;                   // Inner dial (AWA pointer)
    lv_obj_t *ui_aws;                 // ◀── AWS label (center of dial)
    lv_obj_t *obj0;                   // SOG container (black panel)
    lv_obj_t *ui_sog;                 // ◀── SOG label
    lv_obj_t *obj1;                   // "kts" unit label
    // Phase 7: Extended display
    lv_obj_t *extended_container;     // Right panel container
    lv_obj_t *ui_depth;               // ◀── Depth label
    lv_obj_t *ui_depth_label;         // "DEPTH" text
    lv_obj_t *ui_depth_unit;          // "m" unit
    lv_obj_t *ui_cog;                 // ◀── COG label
    lv_obj_t *ui_cog_label;           // "COG" text
    lv_obj_t *ui_heading;             // ◀── Heading label
    lv_obj_t *ui_heading_label;       // "HDG" text
    lv_obj_t *ui_status;              // ◀── Data status indicator
} objects_t;

extern objects_t objects;  // Global instance
```

---

## Complete Path Trace Example

**Example: Apparent Wind Speed (AWS)**

| Step | Location | Code | Data |
|------|----------|------|------|
| 1 | SignalK Server | WebSocket JSON | `{"path": "environment.wind.speedApparent", "value": 9.87}` |
| 2 | `signalk_client.cpp:284` | `_handleMessage(message)` | Raw JSON string |
| 3 | `signalk_client.cpp:317` | `_processDeltaMessage(doc)` | Parsed JSON |
| 4 | `signalk_client.cpp:342` | `_storeValue(path, 9.87, ...)` | Float value: 9.87 m/s |
| 5 | `signalk_client.cpp:383` | `_data_callback(path, cached)` | `SignalKValue` struct |
| 6 | `main.cpp:95` | `instrumentDataHandleSignalK(path, value)` | Callback invoked |
| 7 | `instrument_data.cpp:54` | `MarineUnits::msToKnots(9.87)` | Convert: 19.18 knots |
| 8 | `instrument_data.cpp:54` | `_instrument_data.aws_knots = 19.18` | Store in struct |
| 9 | `main.cpp:185` | `instrumentDataUpdateUI()` | Periodic call (500ms) |
| 10 | `instrument_data.cpp:141` | `snprintf(aws_str, "%5.1f", 19.18)` | Format: " 19.2" |
| 11 | `instrument_data.cpp:142` | `lv_label_set_text(objects.ui_aws, " 19.2")` | **Update display** |

---

## Thread Safety

All data access is protected by FreeRTOS mutexes:

```cpp
// Taking mutex with timeout
if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    // Access shared data
    _instrument_data.aws_knots = value;
    xSemaphoreGive(_data_mutex);
}
```

| Mutex | Purpose | Files |
|-------|---------|-------|
| `SignalKClient::_data_mutex` | Protects `_cached_values` map | `signalk_client.cpp` |
| `_data_mutex` (instrument) | Protects `_instrument_data` struct | `instrument_data.cpp` |

---

## Display Update Trigger

After `lv_label_set_text()` is called, LVGL marks the object as "dirty". The display manager's `loop()` processes these:

```cpp
// display_manager.cpp
void DisplayManager::loop() {
    if (_state == DISPLAY_READY || _state == DISPLAY_BUSY) {
        lv_timer_handler();  // Process pending LVGL updates
    }
}
```

LVGL then calls the flush callback to write to the e-paper:

```cpp
// display_manager.cpp (lines 173-192)
void DisplayManager::_lvglFlushCallback(lv_display_t* disp, 
                                        const lv_area_t* area, 
                                        unsigned char* data) {
    // Draw to e-paper
    _instance->_display->drawImage((uint8_t*)data + 8, 
                                   area->x1, area->y1, 
                                   width, height);
    lv_display_flush_ready(disp);  // Signal complete
}
```

---

---

## Connection Status Overlay

When the SignalK WebSocket connection is lost, a status overlay is displayed:

**File:** `src/user/screen_extensions.c`

```cpp
// Created during screen initialization
connection_status_overlay = lv_label_create(main_screen_obj);
lv_label_set_text(connection_status_overlay, "CONNECTION LOST");
lv_obj_center(connection_status_overlay);
lv_obj_add_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);  // Start hidden
```

**Update Flow (Thread-Safe):**

1. WebSocket callback detects disconnect → sets `_ui_update_pending = true`
2. Main loop calls `signalkClient.loop()` → `updateUIOverlay()`
3. `updateUIOverlay()` calls `show_connection_lost_overlay("RECONNECTING...")`
4. When connection restored → `hide_connection_lost_overlay()`

**Why deferred updates?** LVGL is not thread-safe. WebSocket callbacks run in a different FreeRTOS task. Direct LVGL calls from callbacks cause crashes.

---

## Summary

| SignalK Path | InstrumentData Field | Conversion | UI Element |
|--------------|---------------------|------------|------------|
| `environment.wind.speedApparent` | `aws_knots` | ×1.94384 | `objects.ui_aws` |
| `environment.wind.angleApparent` | `awa_degrees` | rad→deg | AWA pointer |
| `environment.wind.directionTrue` | `twd_degrees` | rad→deg | TWD pointer |
| `navigation.speedOverGround` | `sog_knots` | ×1.94384 | `objects.ui_sog` |
| `navigation.courseOverGroundTrue` | `cog_degrees` | rad→deg | `objects.ui_cog` |
| `navigation.headingTrue` | `heading_degrees` | rad→deg | `objects.ui_heading` |
| `environment.depth.belowTransducer` | `depth_meters` | (none) | `objects.ui_depth` |
| (connection status) | (SignalK state) | - | Connection overlay |
