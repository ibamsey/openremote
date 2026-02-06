# EEZ Widget Binding Guide

**Version:** 1.0  
**Date:** 2026-01-23  
**Status:** Active

## Overview

This guide walks through the complete process of adding a new widget in EEZ Studio that displays a SignalK variable from OpenPlotter. The OpenRemote project uses a metadata-driven binding system that automatically routes SignalK data to UI widgets.

**Note on Code Changes:** ADR-002 mentions "~10 lines (1 metadata entry)" as an improvement over the old approach. In practice, adding a new widget requires **~20-25 lines of code** across multiple files:
- Widget getter: ~3 lines
- InstrumentData fields: ~2 lines  
- PROGMEM constants: ~2 lines
- Binding entry: ~9 lines
- Init wiring: ~3-4 lines
- Reset initialization: ~2 lines

However, this is still a significant improvement over the old approach (~50+ lines) because:
- ✅ Subscriptions are **automatic** (no manual subscription calls needed)
- ✅ UI updates are **automatic** (no manual update code needed)
- ✅ All bindings are in **one place** (metadata table)
- ✅ Formatting is **consistent** (centralized format strings)

### New: Macro Helpers (2026-01-24)

To reduce boilerplate further, the project now includes **compile-time macros** in `include/signalk_binding_macros.h`.

With macros, adding a new widget typically becomes:
- **InstrumentData fields** (still manual): ~2 lines in `include/signalk_client.h`
- **5 macro calls** instead of ~20-25 lines:
  - Getter: `DEFINE_EEZ_WIDGET_GETTER(...)` in `src/user/widget_getters.cpp`
  - Path/widget constants: `DEFINE_BINDING_PATH(...)`, `DEFINE_BINDING_WIDGET(...)` in `src/user/signalk_bindings.cpp`
  - Binding entry: `BINDING_ENTRY(...)` (or `BINDING_ENTRY_WITH_GETTER(...)`) in `src/user/signalk_bindings.cpp`
  - Init wiring: `INIT_BINDING_WIRING_*` in `signalkBindingInit()` (`src/user/signalk_bindings.cpp`)
  - Reset init (optional): `RESET_BINDING_FIELD(...)` in `src/signalk/signalk_client.cpp`

---

## Quick Reference: Complete Workflow

| Step | Action | File(s) | Lines | Notes |
|------|--------|---------|-------|-------|
| 1 | Create widget in EEZ Studio | `instrument.eez-project` | - | Name widget (e.g., `ui_temperature`) |
| 2 | Build/export from EEZ Studio | `src/ui/` | - | Regenerates UI code |
| 3 | Add widget getter (macro) | `src/user/widget_getters.cpp` | ~1 | `DEFINE_EEZ_WIDGET_GETTER(ui_xxx)` |
| 4 | Add data field to InstrumentData | `include/signalk_client.h` | ~2 | Storage + validity flag |
| 5 | Add conversion function (if needed) | `src/user/signalk_conversions.cpp` | ~3 | Usually already exists |
| 6 | Add PROGMEM constants (macros) | `src/user/signalk_bindings.cpp` | ~2 | `DEFINE_BINDING_PATH`, `DEFINE_BINDING_WIDGET` |
| 7 | Add metadata binding entry (macro) | `src/user/signalk_bindings.cpp` | ~1 | `BINDING_ENTRY(...)` |
| 8 | Wire up in init function (macro) | `src/user/signalk_bindings.cpp` | ~1 | `INIT_BINDING_WIRING_*` |
| 9 | Initialize in reset() (optional macro) | `src/signalk/signalk_client.cpp` | ~1 | `RESET_BINDING_FIELD(...)` |
| 10 | Build and test | - | - | Verify data flow |

**Total code changes (typical): ~7-10 lines** (subscriptions are automatic - no manual step needed!)

---

## Step-by-Step Instructions

**Note:** Subscriptions are automatically generated from the metadata table (see `src/signalk/signalk_client.cpp` lines 85-102). You do NOT need to manually add subscription calls - just add the binding entry and it will be subscribed automatically.

### Step 1: Create Widget in EEZ Studio

1. Open `instrument.eez-project` in EEZ Studio
2. Navigate to the screen where you want the widget (typically `main`)
3. Add a new widget (Label, Gauge, etc.)
4. **Important:** Name the widget with a clear, descriptive name:
   - ✅ Good: `ui_temperature`, `ui_pressure`, `ui_rpm`
   - ❌ Bad: `obj4`, `label1`, `widget_new`

**Example:** Adding a temperature display
- Widget type: `Label`
- Widget name: `ui_temperature`
- Position: Wherever you want it on screen
- Style: Configure font, size, color as needed

---

### Step 2: Build/Export from EEZ Studio

1. In EEZ Studio, go to **Build** → **Build** (or press F7)
2. This regenerates all files in `src/ui/`:
   - `screens.c` / `screens.h` - Updated with your new widget
   - `ui.c` / `ui.h` - UI initialization code
   - Other UI files as needed

**⚠️ Warning:** All files in `src/ui/` are regenerated and will overwrite manual changes. Never edit these files directly!

---

### Step 3: Add Widget Getter Function

**File:** `src/user/widget_getters.cpp`

Add a getter function that returns the widget pointer from the EEZ-generated `objects_t` structure:

```cpp
lv_obj_t* get_widget_ui_temperature(void) { 
    return objects.ui_temperature; 
}
```

#### Preferred: Use macro

```cpp
DEFINE_EEZ_WIDGET_GETTER(ui_temperature)
```

**Why getters?** This abstraction layer protects your code from EEZ widget name changes. If EEZ renames `ui_temperature` to `ui_temp`, you only update the getter function.

**Important:** After adding the getter, also add its declaration to `include/user/widget_getters.h`:

```cpp
lv_obj_t* get_widget_ui_temperature(void);
```

This header is automatically included by `signalk_bindings.cpp`, so no manual `extern` declarations are needed elsewhere.

**Example addition:**

```cpp
// In src/user/widget_getters.cpp - add after existing getters
DEFINE_EEZ_WIDGET_GETTER(ui_temperature)

// In include/user/widget_getters.h - add declaration
lv_obj_t* get_widget_ui_temperature(void);
```

---

### Step 4: Add Data Field to InstrumentData

**File:** `include/signalk_client.h`

Find the `InstrumentData` struct definition (around line 45). Add a field to store the converted value:

```cpp
struct InstrumentData {
    // ... existing fields ...
    float temperature_celsius;  // Add your new field
    bool temperature_valid;     // Add validity flag
    // ... rest of struct ...
};
```

**Naming convention:**
- Use descriptive names: `temperature_celsius`, `pressure_hpa`, `engine_rpm`
- Include units in the name: `_celsius`, `_knots`, `_degrees`
- Add a corresponding `_valid` boolean flag

**Example addition:**
```cpp
struct InstrumentData {
    // ... existing fields ...
    
    // Temperature data
    float temperature_celsius;
    bool temperature_valid;
    
    // Metadata
    unsigned long last_update;
    // ... rest of struct ...
};
```

---

### Step 5: Add Conversion Function (If Needed)

**File:** `src/user/signalk_conversions.cpp`

SignalK data comes in SI units (meters/second, radians, Kelvin). Add a conversion function if your variable needs unit conversion:

**Common conversions already available:**
- `convert_identity()` - No conversion (already in correct units)
- `convert_ms_to_knots()` - Meters/second → knots
- `convert_rad_to_deg()` - Radians → degrees
- `convert_kelvin_to_celsius()` - Kelvin → Celsius

**Example:** Adding a new conversion (if needed)

```cpp
// Temperature: Kelvin → Celsius (already exists)
float convert_kelvin_to_celsius(float x) { 
    return MarineUnits::kelvinToCelsius(x); 
}

// Pressure: Pascal → hectopascal (if needed)
float convert_pa_to_hpa(float x) {
    return x / 100.0f;
}
```

**Important:** After adding a new conversion function, also add its declaration to `include/user/signalk_conversions.h`:

```cpp
float convert_pa_to_hpa(float x);
```

This header is automatically included by `signalk_bindings.cpp`, so no manual `extern` declarations are needed elsewhere.

**Check existing conversions first** - many common conversions are already implemented!

---

### Step 6: Add PROGMEM Constants

**File:** `src/user/signalk_bindings.cpp`

Add PROGMEM string constants for the SignalK path and widget name (around lines 36-54):

```cpp
static const char PROGMEM path_temperature[] = "environment.water.temperature";
static const char PROGMEM widget_ui_temperature[] = "ui_temperature";
```

#### Preferred: Use macros

```cpp
DEFINE_BINDING_PATH(temperature, "environment.water.temperature")
DEFINE_BINDING_WIDGET(ui_temperature)
```

**Note:** If you need a custom unit suffix, add it here too:
```cpp
static const char PROGMEM unit_celsius[] = "°C";
```

### Step 7: Add Metadata Binding Entry

**File:** `src/user/signalk_bindings.cpp`

This is the core step - add an entry to the `bindings[]` array that maps the SignalK path to your widget.

**Find the SignalK path:**
- Check OpenPlotter SignalK server: `http://10.42.0.1:3000/signalk/v1/api/vessels/self/`
- Common paths:
  - `environment.water.temperature` - Water temperature
  - `environment.outside.temperature` - Air temperature
  - `propulsion.engine.revolutions` - Engine RPM
  - `navigation.position.latitude` - Latitude
  - See [SignalK Specification](https://signalk.org/specification/1.5.0/doc/vesselsBranch.html) for full list

**Add PROGMEM string constants** (at top of file):

```cpp
static const char PROGMEM path_temperature[] = "environment.water.temperature";
static const char PROGMEM widget_ui_temperature[] = "ui_temperature";
```

**Add binding entry** (in `bindings[]` array):

```cpp
{
    path_temperature,                    // SignalK path
    widget_ui_temperature,               // Widget name
    nullptr,                             // Will be set in init
    nullptr,                             // Will be set in init
    convert_kelvin_to_celsius,           // Conversion function
    format_float1,                       // Format string ("%.1f")
    unit_empty,                          // Unit suffix ("" or "°C")
    false,                               // Is angle? (needs normalization)
    get_widget_ui_temperature            // Widget getter function
},
```

#### Preferred: Use macro

```cpp
BINDING_ENTRY(temperature, ui_temperature, convert_kelvin_to_celsius, format_float1, unit_empty, false)
```

**Field explanations:**

| Field | Purpose | Example |
|-------|---------|---------|
| `signalk_path` | PROGMEM path string | `"environment.water.temperature"` |
| `widget_name` | PROGMEM widget name | `"ui_temperature"` |
| `storage_ptr` | Pointer to `InstrumentData` field | Set in init (Step 7) |
| `valid_ptr` | Pointer to validity flag | Set in init (Step 7) |
| `converter` | Conversion function | `convert_kelvin_to_celsius` |
| `format_string` | printf format | `format_float1` = `"%.1f"` |
| `unit_suffix` | Unit text | `unit_empty` = `""` or `"°C"` |
| `is_angle` | Needs 0-360° normalization? | `false` for temperature |
| `widget_getter` | Function to get widget | `get_widget_ui_temperature` |

**Available format strings:**
- `format_float1` = `"%.1f"` (one decimal)
- `format_float0` = `"%.0f"` (no decimals)

**Available unit suffixes:**
- `unit_empty` = `""`
- `unit_kts` = `" kts"`
- `unit_deg` = `"°"`
- `unit_m` = `" m"`

**Add your own** if needed:
```cpp
static const char PROGMEM unit_celsius[] = "°C";
```

---

### Step 8: Wire Up Storage Pointers in Init Function

**File:** `src/user/signalk_bindings.cpp`

In the `signalkBindingInit()` function (around line 279), wire up the storage and validity pointers:

```cpp
void signalkBindingInit(void) {
    // ... existing initialization ...
    
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        const char* path = bindings[i].signalk_path;
        
        // ... existing if/else blocks ...
        
        else if (strcmp_P(path, path_temperature) == 0) {
            bindings[i].storage_ptr = &data_ptr->temperature_celsius;
            bindings[i].valid_ptr = &data_ptr->temperature_valid;
        }
    }
    
    // ... rest of function ...
}
```

#### Preferred: Use macro

```cpp
INIT_BINDING_WIRING_ELSEIF(temperature, temperature_celsius, temperature_valid)
```

**Important:** Match the path constant name you used in Step 6 (`path_temperature`).

---

### Step 9: Initialize Data Field in reset()

**File:** `src/signalk/signalk_client.cpp`

In the `InstrumentData::reset()` method (around line 18), ensure your new field is initialized:

```cpp
void InstrumentData::reset() {
    // ... existing resets ...
    temperature_celsius = 0.0f;
    temperature_valid = false;
    // ... rest of reset ...
}
```

#### Optional: Use macro

```cpp
RESET_BINDING_FIELD(temperature_celsius, temperature_valid);
```

---

### Step 10: Build and Test

**Note:** Subscriptions are handled automatically! The SignalK client automatically subscribes to all paths in the metadata table (see `src/signalk/signalk_client.cpp` lines 85-102). No manual subscription step needed.

1. **Build firmware:**
   ```powershell
   cd C:\Users\ian\projects\TikiRemote
   pio run -e esp32-s3-devkitc-1
   ```

2. **Upload to device:**
   ```powershell
   pio run -e esp32-s3-devkitc-1 -t upload
   ```

3. **Monitor serial output:**
   ```powershell
   pio device monitor -e esp32-s3-devkitc-1
   ```

4. **Verify:**
   - Widget appears on screen
   - Data updates when SignalK value changes
   - Formatting is correct (decimals, units)
   - No compilation errors

---

## Complete Example: Adding Water Temperature Display

This example shows all code changes needed to add a water temperature widget.

### 1. EEZ Studio
- Create Label widget named `ui_water_temp`
- Position on screen
- Build/export

### 2. `src/user/widget_getters.cpp`

```cpp
lv_obj_t* get_widget_ui_water_temp(void) { 
    return objects.ui_water_temp; 
}
```

### 3. `include/signalk_client.h`

```cpp
struct InstrumentData {
    // ... existing fields ...
    
    // Temperature data
    float water_temp_celsius;
    bool water_temp_valid;
    
    // Metadata
    unsigned long last_update;
    // ... rest ...
};
```

### 4. `src/user/signalk_bindings.cpp`

**Add PROGMEM constants (around lines 36-54):**
```cpp
static const char PROGMEM path_water_temp[] = "environment.water.temperature";
static const char PROGMEM widget_ui_water_temp[] = "ui_water_temp";
static const char PROGMEM unit_celsius[] = "°C";
```

**Add binding entry (in `bindings[]` array around line 65):**
```cpp
{
    path_water_temp,
    widget_ui_water_temp,
    nullptr,
    nullptr,
    convert_kelvin_to_celsius,
    format_float1,
    unit_celsius,
    false,
    get_widget_ui_water_temp
},
```

**Wire up in init function (in `signalkBindingInit()` around line 279):**
```cpp
else if (strcmp_P(path, path_water_temp) == 0) {
    bindings[i].storage_ptr = &data_ptr->water_temp_celsius;
    bindings[i].valid_ptr = &data_ptr->water_temp_valid;
}
```

**Note:** Subscriptions happen automatically - the SignalK client iterates through all bindings and subscribes to their paths at startup. No manual subscription call needed!

### 5. `src/signalk/signalk_client.cpp`

```cpp
void InstrumentData::reset() {
    // ... existing ...
    water_temp_celsius = 0.0f;
    water_temp_valid = false;
    // ... rest ...
}
```

---

## Limitations & Special Cases

The metadata binding system handles most SignalK data automatically, but there are two special cases that require manual handling:

### Battery Voltage

**Why manual:** The SignalK path uses wildcard matching (`electrical.batteries.*.voltage`), but the binding system only supports exact path matches.

**Location:** `src/instrument_data.cpp` - `instrumentDataHandleSignalK()` and `instrumentDataUpdateUI()`

**Pattern:** Manual path matching with `path.startsWith("electrical.batteries.")` and `path.endsWith(".voltage")`, then direct storage and widget update.

### Datetime

**Why manual:** The SignalK value is a string (`navigation.datetime`), but the binding system only handles `float` conversions.

**Location:** `src/instrument_data.cpp` - `instrumentDataHandleDateTime()` and `instrumentDataUpdateUI()`

**Pattern:** Separate callback for string values, manual parsing with `datetime_utils.cpp`, then direct widget update.

**Note:** If you need to add a string-based SignalK value or a wildcard-matched path, follow the patterns in `instrument_data.cpp` for battery voltage or datetime handling.

---

## Troubleshooting

### Widget Doesn't Appear

1. **Check widget name:** Verify exact name matches between EEZ Studio and getter function
2. **Check `screens.h`:** After EEZ build, verify widget exists in `objects_t` struct
3. **Check getter:** Ensure getter function returns correct widget pointer

### Data Doesn't Update

1. **Check SignalK path:** Verify path exists in OpenPlotter SignalK server
2. **Check serial output:** Look for `[SK]` messages showing received data
3. **Check binding:** Verify binding entry is correct in `signalk_bindings.cpp`
4. **Check init:** Ensure storage pointers are set in `signalkBindingInit()`

### Compilation Errors

1. **Widget not found:** EEZ may have renamed widget - check `screens.h`
2. **Missing getter:** Add getter function in `widget_getters.cpp`
3. **Type mismatch:** Ensure conversion function returns `float`

### Widget Shows Wrong Value

1. **Check conversion:** Verify conversion function is correct
2. **Check format:** Ensure format string matches expected precision
3. **Check units:** Verify SignalK units match conversion function

---

## Architecture Notes

### Data Flow

```
OpenPlotter SignalK Server
    │
    │ WebSocket (JSON)
    ▼
SignalK Client (signalk_client.cpp)
    │
    │ onSignalKData() callback
    ▼
Instrument Data Handler (instrument_data.cpp)
    │
    │ signalkBindingHandleData()
    ▼
Metadata Binding System (signalk_bindings.cpp)
    │
    │ Apply conversion, store value
    ▼
InstrumentData struct (thread-safe storage)
    │
    │ signalkBindingUpdateAllWidgets() (every 500ms)
    ▼
Widget Getter (widget_getters.cpp)
    │
    │ lv_label_set_text()
    ▼
LVGL Widget (EEZ-generated)
    │
    ▼
E-paper Display
```

### Thread Safety

- **SignalK callback** runs in WebSocket thread - only stores data (no LVGL calls)
- **UI updates** run in main loop - reads data and updates widgets
- **Mutex protection** ensures thread-safe access to `InstrumentData`

### EEZ Studio Compatibility

All custom code is in preserved directories:
- ✅ `src/user/` - Fully preserved
- ✅ `include/` - Fully preserved
- ❌ `src/ui/` - Regenerated by EEZ (DO NOT EDIT)

---

## Related Documentation

- [ADR-002: SignalK Metadata Binding](adr/002-signalk-metadata-binding.md) - Architecture decision
- [WiFi Client Guide](wifi_client_guide.md) - WiFi stability considerations
- [SignalK Dataflow Design](design/signalk-metadata-binding-dataflow.md) - Detailed data flow
- [Overview](overview.md) - Project documentation index

---

## Quick Checklist

Use this checklist when adding a new widget:

- [ ] Widget created in EEZ Studio with descriptive name
- [ ] EEZ Studio build/export completed
- [ ] Widget getter function added to `widget_getters.cpp` (~1 line with macro)
- [ ] Widget getter declaration added to `include/user/widget_getters.h` (~1 line)
- [ ] Data field added to `InstrumentData` struct in `signalk_client.h` (~1 line)
- [ ] Validity flag added to `InstrumentData` struct (~1 line)
- [ ] Conversion function added (if needed) to `signalk_conversions.cpp` (~3 lines, usually exists)
- [ ] Conversion function declaration added to `include/user/signalk_conversions.h` (if new conversion, ~1 line)
- [ ] PROGMEM path constant added to `signalk_bindings.cpp` (~1 line)
- [ ] PROGMEM widget name constant added to `signalk_bindings.cpp` (~1 line)
- [ ] PROGMEM unit suffix added (if needed) (~1 line)
- [ ] Binding entry added to `bindings[]` array (~9 lines)
- [ ] Storage pointer wired in `signalkBindingInit()` (~2 lines)
- [ ] Validity pointer wired in `signalkBindingInit()` (~1 line)
- [ ] Data field initialized in `InstrumentData::reset()` (~2 lines)
- [ ] **No manual subscription needed** - automatic from metadata table
- [ ] Firmware builds without errors
- [ ] Widget displays on screen
- [ ] Data updates when SignalK value changes
- [ ] Formatting is correct (decimals, units)

---

## Version History

| Version | Date | Changes |
|---------|------|---------|
| 1.0 | 2026-01-23 | Initial guide created |
| 1.1 | 2026-02-06 | Updated to reflect header files (widget_getters.h, signalk_conversions.h) - no manual extern declarations needed. Added Limitations & Special Cases section for battery voltage and datetime. |
