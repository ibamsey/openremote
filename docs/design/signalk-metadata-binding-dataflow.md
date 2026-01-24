# SignalK Metadata Binding System - Data Flow Design

**Version:** 1.0  
**Date:** 2026-01-23  
**Status:** Implemented (Phase 9)

## Overview

This document describes the data flow through the TikiRemote SignalK metadata binding system, from OpenPlotter SignalK server to LVGL UI widget updates. The system uses a two-thread architecture with mutex-protected shared data.

---

## Architecture Overview

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                              ESP32-S3                                        │
│                                                                              │
│  ┌──────────────────────────────┐    ┌────────────────────────────────────┐ │
│  │     WebSocket Event Task     │    │          Main Loop Task            │ │
│  │    (ESP-IDF Event System)    │    │       (Arduino loop())             │ │
│  │                              │    │                                    │ │
│  │  SignalKClient               │    │  instrumentDataUpdateUI()          │ │
│  │  └─ _handleWebSocketEvent()  │    │  └─ signalkBindingUpdateAllWidgets │ │
│  │     └─ _handleMessage()      │    │     └─ lv_label_set_text()         │ │
│  │        └─ _processDeltaMsg() │    │                                    │ │
│  │           └─ _storeValue()   │    │  displayManager.loop()             │ │
│  │              └─ callback()   │    │  └─ lv_timer_handler()             │ │
│  │                              │    │                                    │ │
│  └───────────────┬──────────────┘    └──────────────┬─────────────────────┘ │
│                  │                                  │                       │
│                  │    ┌─────────────────────┐       │                       │
│                  └───►│   InstrumentData    │◄──────┘                       │
│                       │   (mutex-protected) │                               │
│                       │   _instrument_data  │                               │
│                       └─────────────────────┘                               │
│                                                                              │
└─────────────────────────────────────────────────────────────────────────────┘
         ▲                                                    │
         │ WebSocket                                          │ SPI
         │                                                    ▼
┌────────┴────────┐                                 ┌─────────────────┐
│   OpenPlotter   │                                 │   LCD Display   │
│  SignalK Server │                                 │    (800x480)    │
└─────────────────┘                                 └─────────────────┘
```

---

## Two-Thread Architecture

### Thread 1: WebSocket Event Task (ESP-IDF)

- **Context:** ESP-IDF event loop (runs asynchronously)
- **Trigger:** WebSocket data received from SignalK server
- **Responsibilities:**
  - Parse JSON delta messages
  - Convert units via metadata binding
  - Store values in `InstrumentData`
  - Set validity flags

### Thread 2: Main Loop Task (Arduino)

- **Context:** Arduino `loop()` function
- **Frequency:** 10ms loop interval, UI update every 500ms
- **Responsibilities:**
  - Poll WiFi and SignalK connection states
  - Update LVGL widgets from `InstrumentData`
  - Handle LVGL timer events
  - Refresh display

### Thread Safety

Both threads access `InstrumentData` through mutex protection:

```cpp
static InstrumentData _instrument_data;
static SemaphoreHandle_t _data_mutex;

// Writing (WebSocket thread)
if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    _instrument_data.aws_knots = value;
    _instrument_data.wind_valid = true;
    xSemaphoreGive(_data_mutex);
}

// Reading (Main loop thread)
InstrumentData data = instrumentDataGet();  // Returns copy
```

---

## Sequence Diagram: Data Reception Path

```mermaid
sequenceDiagram
    autonumber
    participant OP as OpenPlotter<br/>SignalK Server
    participant WS as ESP WebSocket<br/>(Event Task)
    participant SK as SignalKClient
    participant CB as onSignalKData<br/>Callback
    participant IH as instrumentData<br/>HandleSignalK
    participant MB as signalkBinding<br/>HandleData
    participant ID as InstrumentData<br/>(mutex protected)

    Note over OP,ID: WebSocket Event Task Context

    OP->>WS: WebSocket frame<br/>(JSON delta)
    WS->>SK: WEBSOCKET_EVENT_DATA
    SK->>SK: _handleWebSocketEvent()
    SK->>SK: _handleMessage(json)
    SK->>SK: _processDeltaMessage()
    
    loop For each path/value
        SK->>SK: _storeValue(path, value)
        Note right of SK: Acquires SignalK mutex
        SK->>CB: _data_callback(path, value)
        CB->>IH: instrumentDataHandleSignalK()
        
        Note right of IH: Acquires InstrumentData mutex
        IH->>MB: signalkBindingGetByPath()
        
        alt Path found in metadata
            MB-->>IH: binding*
            IH->>MB: signalkBindingHandleData()
            MB->>MB: converter(value)
            MB->>MB: normalizeAngle() if needed
            MB->>ID: *storage_ptr = converted
            MB->>ID: *valid_ptr = true
        else Fallback (special cases)
            IH->>ID: Manual conversion & storage
        end
        
        Note right of IH: Releases InstrumentData mutex
    end
```

---

## Sequence Diagram: UI Update Path

```mermaid
sequenceDiagram
    autonumber
    participant ML as Main Loop<br/>(Arduino)
    participant UI as instrumentData<br/>UpdateUI
    participant MB as signalkBinding<br/>UpdateAllWidgets
    participant ID as InstrumentData<br/>(mutex protected)
    participant WG as Widget Getters
    participant LV as LVGL<br/>lv_label_set_text
    participant DM as DisplayManager
    participant LCD as LCD Display

    Note over ML,LCD: Main Loop Task Context (every 500ms)

    ML->>ML: loop() @ 10ms
    
    alt Every 500ms
        ML->>UI: instrumentDataUpdateUI()
        
        UI->>UI: custom_screen_main_extensions()<br/>(once, if needed)
        
        UI->>MB: signalkBindingUpdateAllWidgets()
        MB->>ID: instrumentDataGet()
        Note right of ID: Returns thread-safe copy
        ID-->>MB: InstrumentData copy
        
        loop For each binding
            MB->>WG: widget_getter()
            WG-->>MB: lv_obj_t* widget
            
            alt Widget exists
                MB->>MB: snprintf_P(format, value)
                MB->>LV: lv_label_set_text(widget, str)
            end
        end
        
        Note over UI: Special cases (scale pointers)
        UI->>LV: lv_scale_section_set_range()
        UI->>LV: lv_obj_invalidate()
    end
    
    ML->>DM: displayManager.loop()
    DM->>LV: lv_timer_handler()
    
    alt Display refresh needed
        ML->>DM: displayManager.refresh()
        DM->>LCD: SPI flush
    end
```

---

## Component Responsibilities

### SignalKClient (`src/signalk/signalk_client.cpp`)

| Function | Thread | Purpose |
|----------|--------|---------|
| `begin()` | Main | Initialize, auto-subscribe from metadata |
| `connect()` | Main | Establish WebSocket connection |
| `loop()` | Main | Handle reconnection, check staleness |
| `_handleWebSocketEvent()` | Event | Process WebSocket events |
| `_processDeltaMessage()` | Event | Parse JSON, extract paths |
| `_storeValue()` | Event | Cache value, invoke callback |

### InstrumentData Handler (`src/instrument_data.cpp`)

| Function | Thread | Purpose |
|----------|--------|---------|
| `instrumentDataInit()` | Main | Create mutex, init binding system |
| `instrumentDataHandleSignalK()` | Event | Route data through metadata, store |
| `instrumentDataUpdateUI()` | Main | Update LVGL widgets |
| `instrumentDataGet()` | Any | Return thread-safe copy |
| `instrumentDataGetPtr()` | Main | Return pointer (binding init only) |

### Metadata Binding System (`src/user/signalk_bindings.cpp`)

| Function | Thread | Purpose |
|----------|--------|---------|
| `signalkBindingInit()` | Main | Initialize storage pointers |
| `signalkBindingGetByPath()` | Event | Lookup binding by SignalK path |
| `signalkBindingHandleData()` | Event | Convert, store, update widget |
| `signalkBindingUpdateAllWidgets()` | Main | Batch update all widgets |
| `signalkBindingGetAll()` | Main | Return binding array for subscription |

### Widget Getters (`src/user/widget_getters.cpp`)

| Function | Thread | Purpose |
|----------|--------|---------|
| `get_widget_ui_aws()` | Main | Return `objects.ui_aws` |
| `get_widget_ui_sog()` | Main | Return `objects.ui_sog` |
| `get_widget_ui_depth()` | Main | Return `custom_objects.ui_depth` |
| `get_widget_ui_cog()` | Main | Return `custom_objects.ui_cog` |
| `get_widget_ui_heading()` | Main | Return `custom_objects.ui_heading` |
| `get_widget_null()` | Main | Return nullptr (unused bindings) |

---

## Data Flow: Complete Path

### 1. OpenPlotter Sends SignalK Delta

```json
{
  "updates": [{
    "source": {"label": "actisense"},
    "values": [
      {"path": "environment.wind.speedApparent", "value": 5.14}
    ]
  }]
}
```

### 2. WebSocket Event Task Receives Data

```
ESP-IDF Event Loop
    └─► WEBSOCKET_EVENT_DATA
        └─► SignalKClient::_handleWebSocketEvent()
            └─► _handleMessage(json_string)
                └─► _processDeltaMessage(doc)
                    └─► _storeValue("environment.wind.speedApparent", 5.14)
                        └─► _data_callback(path, value)  // onSignalKData()
```

### 3. Callback Routes to Instrument Handler

```
onSignalKData(path, value)
    └─► instrumentDataHandleSignalK(path, value)
        └─► xSemaphoreTake(_data_mutex)  // Acquire mutex
            └─► signalkBindingGetByPath("environment.wind.speedApparent")
                └─► Returns binding* (found in metadata table)
            └─► signalkBindingHandleData(path, 5.14)
                └─► convert_ms_to_knots(5.14) → 9.99 knots
                └─► *binding->storage_ptr = 9.99
                └─► *binding->valid_ptr = true
        └─► xSemaphoreGive(_data_mutex)  // Release mutex
```

### 4. Main Loop Updates UI

```
loop()  // Every 500ms
    └─► instrumentDataUpdateUI()
        └─► signalkBindingUpdateAllWidgets()
            └─► data = instrumentDataGet()  // Thread-safe copy
            └─► For each binding:
                └─► widget = get_widget_ui_aws()
                └─► snprintf(str, "%.1f", 9.99)
                └─► lv_label_set_text(widget, "9.99")
```

### 5. Display Refreshes

```
loop()
    └─► displayManager.loop()
        └─► lv_timer_handler()  // LVGL processes pending updates
    └─► displayManager.refresh()  // Every DISPLAY_UPDATE_INTERVAL_MS
        └─► SPI transfer to LCD
```

---

## Timing Analysis

| Event | Typical Time | Notes |
|-------|--------------|-------|
| SignalK delta reception | ~1-10ms | Network latency |
| JSON parsing | ~1-2ms | ArduinoJson |
| Metadata lookup | <0.1ms | Linear search (~10 entries) |
| Unit conversion | <0.01ms | Inline function |
| Mutex acquire/release | <0.1ms | FreeRTOS semaphore |
| Widget text update | ~0.1ms | LVGL label update |
| Display refresh | ~10-50ms | SPI transfer |

**Total latency:** ~15-65ms from SignalK server to display

---

## WiFi Stability Considerations

**Critical:** The ESP32 WiFi stack runs in a separate FreeRTOS task. Heavy operations in the main loop can interfere with WiFi event handling, causing connection failures.

### Optimizations for WiFi Stability

1. **Early exit when no data:**
   ```cpp
   void signalkBindingUpdateAllWidgets(void) {
       InstrumentData data = instrumentDataGet();
       if (data.last_update == 0) return;  // Skip if no data yet
       // ...
   }
   ```

2. **Pointer offset math instead of string comparisons:**
   ```cpp
   // Efficient: O(1) pointer arithmetic
   ptrdiff_t offset = (char*)binding->storage_ptr - (char*)original;
   float value = *(float*)((char*)&data + offset);
   
   // Avoided: O(n) string comparisons every 500ms
   // if (strcmp_P(path, path_wind_speed_apparent) == 0) ...
   ```

3. **Validity checks per binding:**
   ```cpp
   if (binding->valid_ptr != nullptr && !*(binding->valid_ptr)) {
       continue;  // Skip invalid data
   }
   ```

### What NOT to Do

| Anti-Pattern | Problem |
|--------------|---------|
| Heavy PROGMEM reads in loop | Blocks WiFi event processing |
| Updating widgets with no data | Wastes CPU, may cause flicker |
| Long-running operations without yield | Starves WiFi task |
| Multiple string comparisons per frame | Cumulative overhead breaks WiFi |

See `docs/wifi_client_guide.md` for complete WiFi timing guidelines.

---

## Error Handling

### Mutex Timeout

If mutex acquisition fails (100ms timeout), the operation is skipped:

```cpp
if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    // Process data
    xSemaphoreGive(_data_mutex);
} else {
    // Skip this update (data may be stale)
}
```

### Unknown SignalK Path

If a path is not in the metadata table, fallback to manual handling:

```cpp
const SignalKBinding* binding = signalkBindingGetByPath(path.c_str());
if (binding != nullptr) {
    signalkBindingHandleData(path, value);
} else {
    // Fallback: manual if/else for special cases
}
```

### Widget Not Created

If a widget getter returns nullptr, the update is skipped:

```cpp
lv_obj_t* widget = binding->widget_getter();
if (widget != nullptr) {
    lv_label_set_text(widget, str);
}
// else: silently skip
```

---

## File Structure

```
TikiRemote/
├── include/
│   ├── signalk_binding.h        # Metadata structures
│   ├── signalk_client.h         # SignalK client API
│   └── instrument_data.h        # Instrument handler API
├── src/
│   ├── main.cpp                 # Main loop, callbacks
│   ├── instrument_data.cpp      # Data handler, mutex
│   ├── signalk/
│   │   └── signalk_client.cpp   # WebSocket, JSON parsing
│   └── user/
│       ├── signalk_bindings.cpp # Metadata table
│       ├── signalk_conversions.cpp # Unit conversions
│       └── widget_getters.cpp   # Widget pointer getters
└── docs/
    └── design/
        └── signalk-metadata-binding-dataflow.md  # This document
```

---

## References

- [ADR-002: SignalK Metadata Binding](../adr/002-signalk-metadata-binding.md)
- [EEZ Widget Binding Guide](../eez_widget_binding_guide.md)
- [EEZ Round-Trip Strategy](../../.cursor/plans/eez_round-trip_strategy_c6c77612.plan.md)
