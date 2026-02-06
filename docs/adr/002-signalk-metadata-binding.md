# ADR-002: Metadata-Driven SignalK Binding System

**Status:** Accepted  
**Date:** 2026-01-23  
**Deciders:** Ian  
**Phase:** Phase 9 (Metadata Binding)

## Context

The TikiRemote project receives marine instrument data via SignalK WebSocket from OpenPlotter. Currently, routing SignalK paths to UI widgets requires:

1. **Manual if/else chains** in `instrumentDataHandleSignalK()` - one block per path
2. **Manual subscriptions** - explicit `addSubscription()` calls for each path
3. **Manual UI updates** in `instrumentDataUpdateUI()` - one block per widget
4. **Scattered conversion logic** - unit conversions (m/s→knots, rad→deg) repeated inline

**Problems with current approach:**

- Adding a new SignalK value requires changes in 4+ locations (~50 lines)
- Easy to forget subscriptions or conversions
- Inconsistent formatting across widgets
- Code duplication for similar values

**Constraints:**

- Must be compatible with EEZ Studio round-trip code generation
- Must minimize memory overhead (embedded ESP32-S3 target)
- Must maintain existing widget functionality
- Should not use heavy STL containers (`std::map`, `std::function`)

## Decision

Implement a **lightweight metadata-driven binding system** using:

1. **PROGMEM metadata table** - single source of truth for all bindings
2. **Function pointers** for conversions and widget getters
3. **Direct storage pointers** to `InstrumentData` fields
4. **Auto-subscription** from metadata at startup

### Core Data Structure

```cpp
struct SignalKBinding {
    const char* signalk_path;        // PROGMEM: "environment.wind.speedApparent"
    const char* widget_name;         // PROGMEM: "ui_aws"
    float* storage_ptr;              // Pointer to InstrumentData field
    bool* valid_ptr;                 // Pointer to validity flag
    ConversionFunc converter;        // Function pointer (ms→knots, rad→deg)
    const char* format_string;       // PROGMEM: "%.1f" or "%.0f"
    const char* unit_suffix;         // PROGMEM: " kts" or "°"
    bool is_angle;                   // Needs angle normalization?
    WidgetGetterFunc widget_getter;  // Function to get widget pointer
};
```

### Metadata Table Example

```cpp
static const SignalKBinding bindings[] PROGMEM = {
    {
        "environment.wind.speedApparent",
        "ui_aws",
        &_instrument_data.aws_knots,
        &_instrument_data.wind_valid,
        convert_ms_to_knots,
        "%.1f",
        "",
        false,
        get_widget_ui_aws
    },
    // ... more bindings ...
    { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false, nullptr }
};
```

### Widget Getter Pattern (EEZ Compatibility)

```cpp
// src/user/widget_getters.cpp
// Abstraction layer between metadata and EEZ-generated objects_t

lv_obj_t* get_widget_ui_aws(void) { return objects.ui_aws; }
lv_obj_t* get_widget_ui_sog(void) { return objects.ui_sog; }

// Custom widgets (preserved across EEZ regeneration)
lv_obj_t* get_widget_ui_depth(void) { return custom_objects.ui_depth; }
```

**Why getters?** If EEZ Studio changes a widget name, only the getter needs updating - the metadata table and business logic remain unchanged.

### File Structure

```
include/
  signalk_binding.h          ← Metadata structures
  user/
    widget_getters.h         ← Widget getter declarations
    signalk_conversions.h    ← Conversion function declarations

src/user/
  signalk_conversions.cpp    ← Conversion functions (delegates to MarineUnits)
  widget_getters.cpp         ← Widget pointer getters (EEZ abstraction)
  signalk_bindings.cpp       ← Metadata table + router
```

**Note:** Header files (`widget_getters.h`, `signalk_conversions.h`) eliminate the need for manual `extern` declarations when adding new widgets or conversions.

All new files are in preserved directories (`include/`, `src/user/`) - fully compatible with EEZ round-trip generation.

## Alternatives Considered

### A. std::map with String Keys

```cpp
std::map<String, BindingConfig> bindings;
bindings["environment.wind.speedApparent"] = {...};
```

**Rejected because:**
- `std::map` adds ~8-12 KB flash, ~2-4 KB RAM overhead
- String keys waste memory on repeated path strings
- Dynamic allocation causes heap fragmentation
- Overkill for fixed set of ~10-20 bindings

### B. Full std::function with Lambdas

```cpp
std::function<void(float)> handler = [](float v) { ... };
```

**Rejected because:**
- `std::function` adds significant overhead (~40 bytes per instance)
- Requires C++ RTTI in some implementations
- Plain function pointers achieve same goal with less overhead

### C. Keep Current if/else Pattern

**Rejected because:**
- Does not address maintainability problem
- Adding new values remains tedious and error-prone
- Code duplication continues to grow

### D. EEZ Studio Native Variables Only

**Partially adopted:**
- Native variables are useful for EEZ-created widgets
- But don't help with:
  - Auto-subscription
  - Conversion logic
  - Custom widgets
- Metadata system complements native variables

## Consequences

### Positive

- **Reduced code changes** - Adding new value: ~10 lines (1 metadata entry) vs ~50 lines
- **Single source of truth** - All bindings defined in one place
- **Consistent formatting** - Format strings centralized in metadata
- **Auto-subscription** - No more forgotten subscriptions
- **EEZ compatible** - All custom code in preserved directories
- **Low overhead** - ~200-400 bytes RAM, ~1-2 KB flash

### Negative

- **Initial implementation effort** - Must create infrastructure first
- **Indirection** - Widget access via getters adds one function call
- **Learning curve** - Team must understand metadata pattern

### Neutral

- **Special cases** - AWA/TWD scale pointers still need manual handling
- **Status widget** - Complex logic (staleness) may not fit metadata pattern

## WiFi Stability Considerations

**Critical Discovery (2026-01-23):** The initial implementation caused WiFi connection failures. Heavy operations in the main loop interfere with the ESP32 WiFi event handling.

### Root Cause

1. **PROGMEM string comparisons** - The original `signalkBindingUpdateAllWidgets()` performed ~70 `strcmp_P()` calls every 500ms to map paths to data fields
2. **Unnecessary work** - Widget updates ran even when no SignalK data had been received (WiFi not connected)
3. **Timing conflict** - The ESP32 WiFi stack runs in a separate FreeRTOS task; heavy main loop work can starve WiFi event processing

### Optimizations Applied

1. **Pointer offset math** - Replaced `strcmp_P()` chain with direct pointer arithmetic:
   ```cpp
   // OLD: O(n*m) string comparisons
   if (strcmp_P(path, path_wind_speed_apparent) == 0) value = data.aws_knots;
   else if (strcmp_P(path, ...) == 0) ...
   
   // NEW: O(1) pointer arithmetic
   ptrdiff_t offset = (char*)binding->storage_ptr - (char*)original;
   float value = *(float*)((char*)&data + offset);
   ```

2. **Early exit on no data** - Skip all work when WiFi/SignalK not connected:
   ```cpp
   if (data.last_update == 0) return;  // No data received yet
   ```

3. **Validity flag checks** - Skip individual bindings when data invalid:
   ```cpp
   if (binding->valid_ptr != nullptr && !*(binding->valid_ptr)) continue;
   ```

### Performance Impact

| Metric | Before | After |
|--------|--------|-------|
| strcmp_P calls per update | ~70 | 0 |
| Work when disconnected | Full loop | None |
| WiFi connection | Failed | Stable |
| First connect time | N/A (failed) | ~500ms |

### Lessons Learned

- **Always consider WiFi impact** - Heavy operations in main loop can break WiFi
- **Guard expensive loops** - Check validity/connection before iterating
- **Avoid PROGMEM in hot paths** - Use pointers/offsets set at init time
- **Test WiFi early** - WiFi stability should be a go/no-go gate for new features

See `docs/wifi_client_guide.md` for complete WiFi timing guidelines.

### Additional Threading Discovery (2026-01-29)

**LVGL is not thread-safe.** Calling LVGL functions (e.g., `show_connection_lost_overlay()`) from WebSocket event callbacks causes crashes or hangs because the callback runs in a different FreeRTOS task.

**Solution:** Defer UI updates to the main loop:

```cpp
// WebSocket callback - just set flag
static volatile bool _ui_update_pending = true;
static volatile SignalKState _ui_pending_state = new_state;

// Main loop - safe to call LVGL
void SignalKClient::updateUIOverlay() {
    if (_ui_update_pending) {
        _ui_update_pending = false;
        show_connection_lost_overlay(...);  // LVGL call
    }
}
```

This pattern should be used for **any** UI updates triggered by callbacks running outside the main task.

## Implementation Plan

### Phase 1: Infrastructure
- Create `include/signalk_binding.h`
- Create `src/user/signalk_conversions.cpp` + `include/user/signalk_conversions.h`
- Create `src/user/widget_getters.cpp` + `include/user/widget_getters.h`

### Phase 2: Metadata Table
- Create `src/user/signalk_bindings.cpp`
- Define all existing bindings

### Phase 3: Integration
- Update `instrumentDataHandleSignalK()` to use metadata
- Keep if/else fallback for special cases
- Add auto-subscription from metadata

### Phase 4: Testing
- Verify all existing widgets work
- Verify SignalK data flows correctly
- Check memory usage

### Phase 5: Documentation
- Update `eez_widget_binding_guide.md`
- Add example for adding new values

## EEZ Studio Compatibility

### Safe (Preserved Across Regeneration)

| Component | Location | Notes |
|-----------|----------|-------|
| Metadata table | `src/user/signalk_bindings.cpp` | Fully preserved |
| Widget getters | `src/user/widget_getters.cpp` | May need updates if EEZ renames widgets |
| Widget getter headers | `include/user/widget_getters.h` | Fully preserved |
| Conversions | `src/user/signalk_conversions.cpp` | Delegates to `MarineUnits` namespace |
| Conversion headers | `include/user/signalk_conversions.h` | Fully preserved |
| Binding header | `include/signalk_binding.h` | Fully preserved |

### Requires Attention After EEZ Regeneration

1. **Widget name changes** - Update getter function (1 line)
2. **New EEZ widgets** - Add new getter function

### Post-Regeneration Workflow

1. Build firmware (fails if widget names changed)
2. Check `src/ui/screens.h` for actual widget names
3. Update getters in `widget_getters.cpp`
4. Rebuild and test

## Verification

### Build Test
```powershell
cd C:\Users\ian\projects\TikiRemote
pio run -e esp32-s3-devkitc-1
```

### Memory Check
```
After Implementation:
RAM:   30.8% (100,896 bytes from 327,680 bytes)
Flash: 35.9% (1,200,685 bytes from 3,342,336 bytes)
```

Memory overhead is within acceptable limits.

### Functional Test
- All existing widgets display correctly
- SignalK data updates in real-time
- AWA/TWD scale pointers still work
- Status indicator shows correct state

## References

- Agent Guidelines: `agents.md`
- Widget Binding Guide: `docs/eez_widget_binding_guide.md`
- Widget Quick Checklist: `docs/eez_widget_quick_checklist.md`
- WiFi Client Guide: `docs/wifi_client_guide.md`
