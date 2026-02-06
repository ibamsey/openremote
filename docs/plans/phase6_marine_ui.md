# Phase 6: Marine Instrument UI - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Implement a marine instrument display UI using LVGL, showing real-time SignalK data (wind speed/angle, SOG, COG, depth) on the 5.79" e-paper display.

**Project Location**: `C:\Users\ian\projects\OpenRemote`

**Builds On**: Phase 5 (SignalK Integration) - WiFi connectivity, display manager, and SignalK WebSocket client are all working.

**Success Criteria**:
- Marine instrument UI displays correctly on e-paper (792x272, rotated 90° for portrait orientation)
- Wind dial shows apparent wind angle pointer (AWA)
- True wind direction indicator (TWD) shown on outer ring
- Apparent wind speed (AWS) displayed in large digits
- Speed over ground (SOG) displayed prominently
- All values update when SignalK data is received
- No memory leaks or display artifacts
- Code is modular and maintainable

**Estimated Time**: 3-4 hours

---

## Prerequisites

### Phase 5 Completion
- SignalK client connected and receiving data
- WiFi stable
- Display initialized with test screen
- Git repository with `v0.5.0` tag

### Reference Files (from original project)
- `5.79-inch-E-ink-dashboard-with-LVGL-9/src/ui/*` - EEZ-generated UI code
- `5.79-inch-E-ink-dashboard-with-LVGL-9/src/user/screen_extensions.*` - Custom UI extensions
- `5.79-inch-E-ink-dashboard-with-LVGL-9/src/main.cpp` - Data binding reference

---

## Step 1: Copy EEZ-Generated UI Files

### 1.1 Create UI Directory Structure

**Action**: Ensure the UI directories exist in OpenRemote:

```powershell
cd C:\Users\ian\projects\OpenRemote
New-Item -ItemType Directory -Path src\ui -Force
New-Item -ItemType Directory -Path src\user -Force
```

### 1.2 Copy UI Files from Reference Project

**Action**: Copy the EEZ-generated UI files:

```powershell
# Copy UI files
Copy-Item "C:\Users\ian\projects\crowPanelWeather\5.79-inch-E-ink-dashboard-with-LVGL-9\src\ui\*" -Destination "C:\Users\ian\projects\OpenRemote\src\ui\" -Recurse

# Copy user extensions
Copy-Item "C:\Users\ian\projects\crowPanelWeather\5.79-inch-E-ink-dashboard-with-LVGL-9\src\user\*" -Destination "C:\Users\ian\projects\OpenRemote\src\user\" -Recurse
```

**Files Copied**:
- `src/ui/actions.h` - Action callbacks
- `src/ui/fonts.h` - Font declarations
- `src/ui/images.c`, `images.h` - Image assets
- `src/ui/screens.c`, `screens.h` - Screen definitions (main screen)
- `src/ui/structs.h` - Data structures
- `src/ui/styles.c`, `styles.h` - LVGL styles
- `src/ui/ui.c`, `ui.h` - Main UI init
- `src/ui/vars.h` - Variables
- `src/ui/ui_font_*.c` - Oswald font files (14, 36, 48, 85, 125 pt)
- `src/user/screen_extensions.c`, `screen_extensions.h` - Custom dial extensions

**Verification**:
- All files exist in `src/ui/` and `src/user/`

---

## Step 2: Update `platformio.ini` for UI Source Directories

### 2.1 Add UI Source Filters

**File**: `OpenRemote/platformio.ini`

**Action**: Update `build_src_filter` to include the UI directories:

```ini
; Include src subdirectories
build_src_filter = +<*> +<wifi/> +<display/> +<signalk/> +<ui/> +<user/>
```

**Verification**:
- `platformio.ini` updated

---

## Step 3: Modify DisplayManager to Use EEZ UI

### 3.1 Update `display_manager.h`

**File**: `OpenRemote/include/display_manager.h`

**Action**: Add method to wait for initial display flush and remove test screen code:

```cpp
// Add to public methods:
void waitForInitialFlush();    // Wait for first screen flush to complete
bool isInitialFlushComplete() const { return _initial_flush_complete; }

// Add to private members:
bool _initial_flush_complete;
```

### 3.2 Update `display_manager.cpp`

**File**: `OpenRemote/src/display/display_manager.cpp`

**Action**: 
1. Include the EEZ UI header
2. Call `ui_init()` instead of creating test labels
3. Add `waitForInitialFlush()` method

**Changes**:

```cpp
// Add includes at top:
#include "ui/ui.h"
#include "ui/screens.h"

// In _initLVGL(), replace test screen creation with:
void DisplayManager::_initLVGL() {
    // ... existing LVGL init code ...
    
    // Initialize EEZ-generated UI
    ui_init();
    Serial.println("[DISPLAY] EEZ UI initialized");
    
    _initial_flush_complete = false;
}

// Add new method:
void DisplayManager::waitForInitialFlush() {
    Serial.println("[DISPLAY] Waiting for initial display flush...");
    unsigned long start = millis();
    while (!_initial_flush_complete && millis() - start < 30000) {
        lv_timer_handler();
        delay(100);
    }
    if (_initial_flush_complete) {
        Serial.println("[DISPLAY] Initial flush complete");
    } else {
        Serial.println("[DISPLAY] WARNING: Initial flush timeout");
    }
}

// In flush callback, track when bottom-right corner is flushed:
// Add to existing _flushCallback:
if (area->x1 + (area->x2 - area->x1 + 1) == DISPLAY_WIDTH && 
    area->y1 + (area->y2 - area->y1 + 1) == DISPLAY_HEIGHT) {
    _initial_flush_complete = true;
}
```

**Verification**:
- DisplayManager compiles with UI includes

---

## Step 4: Create Instrument Data Handler Module

### 4.1 Create `include/instrument_data.h`

**File**: `OpenRemote/include/instrument_data.h`

**Action**: Create a header for instrument data storage and UI update functions:

```cpp
#ifndef INSTRUMENT_DATA_H
#define INSTRUMENT_DATA_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "signalk_client.h"

// Unit conversion utilities
namespace MarineUnits {
    inline float msToKnots(float ms) { return ms * 1.94384f; }
    inline float knotsToMs(float knots) { return knots / 1.94384f; }
    inline float radToDegrees(float rad) { return rad * 180.0f / 3.14159265359f; }
    inline float degreesToRad(float deg) { return deg * 3.14159265359f / 180.0f; }
    
    // Normalize angle to 0-360 degrees
    inline float normalizeAngle(float angle) {
        while (angle < 0) angle += 360.0f;
        while (angle >= 360.0f) angle -= 360.0f;
        return angle;
    }
}

// Initialize instrument data handler
void instrumentDataInit();

// Handle incoming SignalK data (called from SignalK callback)
void instrumentDataHandleSignalK(const String& path, const SignalKValue& value);

// Update the UI with current instrument data (call periodically)
void instrumentDataUpdateUI();

// Get access to current instrument data (thread-safe)
InstrumentData instrumentDataGet();

// Check if any data is valid and recent
bool instrumentDataIsValid(unsigned long stale_threshold_ms = 30000);

#endif // INSTRUMENT_DATA_H
```

### 4.2 Create `src/instrument_data.cpp`

**File**: `OpenRemote/src/instrument_data.cpp`

**Action**: Create implementation that:
- Stores SignalK data in thread-safe manner
- Converts units (m/s to knots, radians to degrees)
- Updates LVGL UI elements
- Manages wind angle pointers on the dial

```cpp
#include "instrument_data.h"
#include "ui/screens.h"
#include "user/screen_extensions.h"
#include <lvgl.h>

// Thread-safe instrument data storage
static InstrumentData _instrument_data;
static SemaphoreHandle_t _data_mutex = nullptr;
static bool _extensions_added = false;

// ============================================================================
// Initialization
// ============================================================================

void instrumentDataInit() {
    _data_mutex = xSemaphoreCreateMutex();
    if (_data_mutex == nullptr) {
        Serial.println("[INSTRUMENTS] ERROR: Failed to create mutex!");
    }
    _instrument_data.reset();
    _extensions_added = false;
    Serial.println("[INSTRUMENTS] Initialized");
}

// ============================================================================
// SignalK Data Handler
// ============================================================================

void instrumentDataHandleSignalK(const String& path, const SignalKValue& value) {
    if (_data_mutex == nullptr) return;
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _instrument_data.last_update = millis();
        
        // Wind data
        if (path == "environment.wind.speedApparent") {
            _instrument_data.aws_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.angleApparent") {
            _instrument_data.awa_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.speedTrue") {
            _instrument_data.tws_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.directionTrue") {
            _instrument_data.twd_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.wind_valid = true;
        }
        // Navigation data
        else if (path == "navigation.speedOverGround") {
            _instrument_data.sog_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.courseOverGroundTrue") {
            _instrument_data.cog_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.headingTrue") {
            _instrument_data.heading_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.position.latitude") {
            _instrument_data.latitude = value.value;
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.position.longitude") {
            _instrument_data.longitude = value.value;
            _instrument_data.nav_valid = true;
        }
        // Depth data
        else if (path == "environment.depth.belowKeel" || 
                 path == "environment.depth.belowTransducer") {
            _instrument_data.depth_meters = value.value;
            _instrument_data.depth_valid = true;
        }
        
        xSemaphoreGive(_data_mutex);
    }
}

// ============================================================================
// UI Update
// ============================================================================

void instrumentDataUpdateUI() {
    if (_data_mutex == nullptr) return;
    
    // Add screen extensions once (after first layout)
    if (!_extensions_added && objects.main != nullptr) {
        Serial.println("[INSTRUMENTS] Adding screen extensions...");
        custom_screen_main_extensions(objects.main);
        _extensions_added = true;
    }
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        const int16_t marker_size = 2;  // Width of wind direction marker
        
        // Update wind display
        if (_instrument_data.wind_valid) {
            // Apparent wind speed label
            if (objects.ui_aws != nullptr) {
                char aws_str[8];
                snprintf(aws_str, sizeof(aws_str), "%5.1f", _instrument_data.aws_knots);
                lv_label_set_text(objects.ui_aws, aws_str);
            }
            
            // Apparent wind angle pointer
            lv_scale_section_t* awd_ptr = get_extension_awd_pointer();
            if (awd_ptr != nullptr && objects.dial != nullptr) {
                int32_t awd_d = (int32_t)_instrument_data.awa_degrees;
                lv_scale_section_set_range(awd_ptr, awd_d - marker_size, awd_d + marker_size);
                lv_obj_invalidate(objects.dial);
            }
            
            // True wind direction pointer
            lv_scale_section_t* twd_ptr = get_extension_twd_pointer();
            if (twd_ptr != nullptr && objects.awd_indicator != nullptr) {
                int32_t twd_d = (int32_t)_instrument_data.twd_degrees;
                lv_scale_section_set_range(twd_ptr, twd_d - marker_size, twd_d + marker_size);
                lv_obj_invalidate(objects.awd_indicator);
            }
        }
        
        // Update SOG display
        if (_instrument_data.nav_valid) {
            if (objects.ui_sog != nullptr) {
                char sog_str[8];
                snprintf(sog_str, sizeof(sog_str), "%4.1f", _instrument_data.sog_knots);
                lv_label_set_text(objects.ui_sog, sog_str);
            }
        }
        
        xSemaphoreGive(_data_mutex);
    }
}

// ============================================================================
// Data Access
// ============================================================================

InstrumentData instrumentDataGet() {
    InstrumentData copy;
    if (_data_mutex != nullptr && xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        copy = _instrument_data;
        xSemaphoreGive(_data_mutex);
    }
    return copy;
}

bool instrumentDataIsValid(unsigned long stale_threshold_ms) {
    bool valid = false;
    if (_data_mutex != nullptr && xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        unsigned long age = millis() - _instrument_data.last_update;
        valid = (_instrument_data.wind_valid || _instrument_data.nav_valid || _instrument_data.depth_valid)
                && age < stale_threshold_ms;
        xSemaphoreGive(_data_mutex);
    }
    return valid;
}
```

**Verification**:
- File compiles without errors

---

## Step 5: Update `main.cpp` for UI Integration

### 5.1 Update `main.cpp`

**File**: `OpenRemote/src/main.cpp`

**Action**: Integrate instrument data handler:

1. Include the new header
2. Initialize instrument data in setup()
3. Route SignalK callbacks to instrument handler
4. Call UI update in loop()
5. Wait for initial display flush before adding extensions

**Key Changes**:

```cpp
// Add include:
#include "instrument_data.h"

// In setup(), after display init:
instrumentDataInit();

// Wait for initial UI flush
if (display_initialized) {
    displayManager.waitForInitialFlush();
}

// Modify SignalK callback:
void onSignalKData(const String& path, const SignalKValue& value) {
    // Route to instrument data handler
    instrumentDataHandleSignalK(path, value);
    
    // Debug logging (optional)
#if DEBUG_SIGNALK
    if (!value.is_string) {
        Serial.printf("[SK] %s = %.2f\n", path.c_str(), value.value);
    }
#endif
}

// In loop(), add UI update:
// Update instrument display (every 500ms)
static unsigned long last_ui_update = 0;
if (display_initialized && signalk_initialized && now - last_ui_update >= 500) {
    last_ui_update = now;
    instrumentDataUpdateUI();
}
```

**Verification**:
- `main.cpp` compiles

---

## Step 6: Fix Screen Extensions for LVGL 9

### 6.1 Update `screen_extensions.c` for LVGL 9 API

**File**: `OpenRemote/src/user/screen_extensions.c`

**Action**: Ensure LVGL 9 API compatibility. The original code uses `lv_scale_set_section_style_main()` which may have changed. Review and update:

```cpp
// Verify these LVGL 9 functions are correct:
// - lv_scale_set_angle_range()
// - lv_scale_add_section()
// - lv_scale_section_set_range()
// - lv_style_set_arc_width()
```

The screen extensions create:
1. AWD pointer (apparent wind angle) on the main dial
2. TWD pointer (true wind direction) on the outer indicator ring

**Verification**:
- No compilation errors from screen_extensions.c

---

## Step 7: Build and Test

### 7.1 Kill Any Running Monitors

```powershell
taskkill /F /IM python.exe 2>$null
Start-Sleep -Seconds 2
```

### 7.2 Build Firmware

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Expected**:
- Build succeeds
- No errors related to UI, fonts, or screen extensions

### 7.3 Upload Firmware

```powershell
pio run -e esp32-s3-devkitc-1 -t upload
```

### 7.4 Monitor Serial Output

```powershell
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

**Expected Serial Output**:
```
========================================
  OpenRemote - Marine Instrument Display
  Phase 6: Marine UI
========================================

[INIT] Starting display manager...
[DISPLAY] EEZ UI initialized
[DISPLAY] Waiting for initial display flush...
[DISPLAY] Initial flush complete
[INSTRUMENTS] Initialized
[INSTRUMENTS] Adding screen extensions...
...
✓ WiFi Connected
✓ SignalK Connected
[SK] environment.wind.speedApparent = X.XX
[SK] environment.wind.angleApparent = X.XX
...
```

### 7.5 Verify Display

**Expected on E-Paper Display**:
- Wind dial on left side (272x272 square)
- Wind direction markers on dial (AWA and TWD)
- AWS value in center of dial (e.g., "12.5")
- SOG panel on right side (black background with white text)
- "kts" labels near values

**Verification**:
- Display shows marine instrument layout
- Wind angle markers update when data changes
- AWS and SOG values update with SignalK data

---

## Step 8: Git Commit and Tag

### 8.1 Commit Changes

```powershell
cd C:\Users\ian\projects\OpenRemote
git add -A
git commit -m "Phase 6: Marine Instrument UI with SignalK data binding"
```

### 8.2 Tag Release

```powershell
git tag -a v0.6.0 -m "Release v0.6.0: Marine Instrument UI"
```

**Verification**:
- `git log --oneline` shows commit
- `git tag` shows `v0.6.0`

---

## Success Criteria Summary

Phase 6 is complete when:

1. ✓ EEZ UI files copied to OpenRemote project
2. ✓ platformio.ini includes ui/ and user/ source directories
3. ✓ DisplayManager uses ui_init() instead of test screen
4. ✓ InstrumentData module handles SignalK data and UI updates
5. ✓ Screen extensions add wind direction pointers to dial
6. ✓ AWS and SOG labels update with live data
7. ✓ Firmware builds and uploads successfully
8. ✓ E-paper displays marine instrument UI
9. ✓ Data updates visible when SignalK sends new values
10. ✓ No memory leaks or crashes
11. ✓ All changes committed and tagged `v0.6.0`

---

## UI Layout Reference

```
+------------------+-------------+-------------------+
|                  |             |                   |
|    WIND DIAL     |    SOG      |    (Future:       |
|   272 x 272      | 180 x 272   |    COG/Depth)     |
|                  |             |    340 x 272      |
|   +----------+   |             |                   |
|   | AWA ring |   |   XX.X      |                   |
|   |  +----+  |   |   kts       |                   |
|   |  |AWS |  |   |             |                   |
|   |  |12.5|  |   |             |                   |
|   |  +----+  |   |             |                   |
|   +----------+   |             |                   |
|                  |             |                   |
+------------------+-------------+-------------------+
      0-272          272-452        452-792

Note: Display is 792x272 but used in portrait (rotated 90°)
      so appears as 272 width x 792 height on physical display
```

---

## Files Modified/Created

| File | Purpose |
|------|---------|
| `src/ui/*` | EEZ-generated UI code (copied) |
| `src/user/*` | Screen extensions (copied) |
| `platformio.ini` | Add ui/ and user/ source filters |
| `include/display_manager.h` | Add waitForInitialFlush() |
| `src/display/display_manager.cpp` | Use ui_init(), track flush |
| `include/instrument_data.h` | Instrument data handler header |
| `src/instrument_data.cpp` | SignalK to UI binding |
| `src/main.cpp` | Integrate instrument data handler |
| `docs/plans/phase6_marine_ui.md` | This plan |

---

## Troubleshooting

### Build Errors with Fonts

If font files fail to compile:
1. Check LVGL version compatibility
2. Ensure font files match LVGL 9 format
3. May need to regenerate fonts using LVGL font converter

### Display Shows Garbled Output

1. Check display rotation settings in DisplayManager
2. Verify buffer sizes match display dimensions
3. Check SPI pin assignments

### Wind Markers Not Moving

1. Verify `custom_screen_main_extensions()` is called after initial flush
2. Check that `lv_obj_invalidate()` is called after setting section range
3. Verify SignalK data paths match expected values

### Data Not Updating

1. Check SignalK callback is routing to `instrumentDataHandleSignalK()`
2. Verify mutex is being acquired successfully
3. Check SignalK paths in callback match expected paths

---

## Next Steps

Once Phase 6 is complete and approved:

- **Phase 7**: Extended Instrument Display
  - Add depth display panel
  - Add COG/heading display
  - Add data validity indicators (stale data warning)
  - Consider multiple screen layouts (sailing mode, motoring mode)

---

**End of Phase 6 Plan**
