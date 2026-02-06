# Phase 8: UI Polish and Status Indicators - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Polish the marine instrument UI by adding status indicators for WiFi and SignalK connectivity, adding missing labels, and optimizing the display refresh behavior.

**Project Location**: `C:\Users\ian\projects\OpenRemote`

**Builds On**: Phase 7 (Extended Instrument Display) - All instruments displaying correctly.

**Success Criteria**:
- WiFi signal strength indicator visible on display
- SignalK connection status indicator visible
- "SOG" label added to speed panel
- Display refresh optimized (reduced full refreshes)
- Version number displayed on startup
- All existing functionality continues working
- No memory leaks or performance issues
- Code is maintainable

**Estimated Time**: 2-3 hours

---

## Current Screen Layout

```
+------------------+-------------+-------------------+
|                  |             |    DEPTH          |
|    WIND DIAL     |    SOG      |    12.5 m         |
|   (AWA/TWD)      |   2.0 kt    |                   |
|                  |             |    COG   HDG      |
|   AWS: 10.0 kt   |  [missing   |   046°   044°     |
|                  |   label]    |                   |
|                  |             |   [LIVE]          |
+------------------+-------------+-------------------+
                                 ^ Status indicator exists
                                   but no WiFi/SK icons
```

**Issues to Address**:
1. SOG panel missing "SOG" label
2. No WiFi signal strength indicator
3. No SignalK connection icon
4. Full refresh every 5 seconds causes flicker

---

## Prerequisites

### Phase 7 Completion
- Extended display showing depth, COG, heading
- Status indicator showing LIVE/OLD/STALE/NO DATA
- Git repository with `v0.7.0` tag

### Hardware
- ESP32-S3 with e-paper display connected
- OpenPlotter server running SignalK

---

## Step 1: Add SOG Label to Speed Panel

### 1.1 Update `src/ui/screens.h`

Add new object pointer:

```c
typedef struct _objects_t {
    // ... existing members ...
    lv_obj_t *ui_sog_label;      // Phase 8: "SOG" label for speed panel
    lv_obj_t *ui_wifi_icon;      // Phase 8: WiFi signal indicator
    lv_obj_t *ui_signalk_icon;   // Phase 8: SignalK status indicator
} objects_t;
```

### 1.2 Update `src/ui/screens.c`

Add the SOG label inside the black SOG panel (after `ui_sog` creation):

```c
// Inside the obj0 (SOG container) block, after ui_sog:
{
    // SOG label
    lv_obj_t *obj = lv_label_create(parent_obj);
    objects.ui_sog_label = obj;
    lv_obj_set_pos(obj, 130, 237);
    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(obj, &lv_font_montserrat_18, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_rotation(obj, -900, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(obj, "SOG");
}
```

**Verification**:
- "SOG" label appears at top of speed panel
- White text on black background

---

## Step 2: Add WiFi Signal Strength Indicator

### 2.1 Design

Display WiFi signal as text indicator with RSSI interpretation:

| RSSI | Display | Meaning |
|------|---------|---------|
| > -50 | `WiFi ████` | Excellent |
| > -60 | `WiFi ███░` | Good |
| > -70 | `WiFi ██░░` | Fair |
| > -80 | `WiFi █░░░` | Weak |
| ≤ -80 | `WiFi ░░░░` | Poor |
| N/A | `WiFi ----` | Disconnected |

### 2.2 Update `src/ui/screens.c`

Add WiFi indicator in the extended container (bottom area):

```c
// WiFi signal indicator
{
    lv_obj_t *obj = lv_label_create(parent_obj);
    objects.ui_wifi_icon = obj;
    lv_obj_set_pos(obj, 200, 20);
    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(obj, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(obj, "WiFi ----");
}
```

### 2.3 Update `src/instrument_data.cpp`

Add function to update WiFi indicator:

```cpp
// Add at top of file
#include "wifi_manager.h"

// Add in instrumentDataUpdateUI():
// Update WiFi indicator
if (objects.ui_wifi_icon != nullptr) {
    if (wifiManager.isConnected()) {
        int8_t rssi = wifiManager.getRSSI();
        const char* bars;
        if (rssi > -50) bars = "WiFi ####";
        else if (rssi > -60) bars = "WiFi ###.";
        else if (rssi > -70) bars = "WiFi ##..";
        else if (rssi > -80) bars = "WiFi #...";
        else bars = "WiFi ....";
        
        lv_label_set_text(objects.ui_wifi_icon, bars);
        lv_obj_set_style_text_color(objects.ui_wifi_icon, 
            lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        lv_label_set_text(objects.ui_wifi_icon, "WiFi ----");
        lv_obj_set_style_text_color(objects.ui_wifi_icon, 
            lv_color_hex(0xffcc0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}
```

**Verification**:
- WiFi indicator updates based on signal strength
- Shows "WiFi ----" when disconnected (red text)
- Shows bars when connected (gray text)

---

## Step 3: Add SignalK Connection Indicator

### 3.1 Update `src/ui/screens.c`

Add SignalK indicator next to WiFi:

```c
// SignalK status indicator
{
    lv_obj_t *obj = lv_label_create(parent_obj);
    objects.ui_signalk_icon = obj;
    lv_obj_set_pos(obj, 220, 20);
    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(obj, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(obj, lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
    lv_label_set_text(obj, "SK --");
}
```

### 3.2 Update `src/instrument_data.cpp`

Add SignalK status update:

```cpp
// Add at top
#include "signalk_client.h"

// Add in instrumentDataUpdateUI():
// Update SignalK indicator
if (objects.ui_signalk_icon != nullptr) {
    if (signalkClient.isConnected()) {
        lv_label_set_text(objects.ui_signalk_icon, "SK OK");
        lv_obj_set_style_text_color(objects.ui_signalk_icon, 
            lv_color_hex(0xff008800), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        SignalKState state = signalkClient.getState();
        if (state == SK_RECONNECTING) {
            lv_label_set_text(objects.ui_signalk_icon, "SK ..");
            lv_obj_set_style_text_color(objects.ui_signalk_icon, 
                lv_color_hex(0xffcc8800), LV_PART_MAIN | LV_STATE_DEFAULT);
        } else {
            lv_label_set_text(objects.ui_signalk_icon, "SK --");
            lv_obj_set_style_text_color(objects.ui_signalk_icon, 
                lv_color_hex(0xffcc0000), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
    }
}
```

**Verification**:
- "SK OK" (green) when connected
- "SK .." (orange) when reconnecting
- "SK --" (red) when disconnected

---

## Step 4: Optimize Display Refresh

### 4.1 Update `include/config.h`

Add display refresh configuration:

```c
// Display refresh optimization
#define DISPLAY_FULL_REFRESH_INTERVAL_MS 60000   // Full refresh every 60 seconds
#define DISPLAY_PARTIAL_UPDATE_INTERVAL_MS 500   // Partial updates every 500ms
```

### 4.2 Update `src/main.cpp`

Change the display refresh logic to reduce full refreshes:

```cpp
// In loop():
static unsigned long last_full_refresh = 0;

// Periodic full refresh (every 60 seconds) for e-paper ghosting cleanup
if (display_initialized && now - last_full_refresh >= DISPLAY_FULL_REFRESH_INTERVAL_MS) {
    last_full_refresh = now;
    displayManager.refresh();  // Full refresh
    Serial.println("[DISPLAY] Periodic full refresh");
}

// Partial updates handled by LVGL automatically via displayManager.loop()
```

### 4.3 Update `src/display/display_manager.cpp`

Ensure partial updates work correctly:

```cpp
// In _lvglFlushCallback:
// Only trigger full refresh for full-screen updates
bool is_full_screen = (area->x1 == 0 && area->y1 == 0 && 
                       width == DISPLAY_WIDTH && height == DISPLAY_HEIGHT);

if (is_full_screen) {
    _instance->_display->display();  // Full refresh
} else {
    _instance->_display->displayWindow(area->x1, area->y1, width, height);  // Partial
}
```

**Verification**:
- Full refresh only every 60 seconds
- Partial updates work for individual labels
- Reduced display flickering

---

## Step 5: Update Status Area Layout

### 5.1 Revised Extended Panel Layout

```
+-----------------------------------+
|  DEPTH         | WiFi ####  SK OK |
|  12.5 m        |                  |
|                |                  |
|  COG    HDG    |                  |
|  046°   044°   |                  |
|                |                  |
|  [LIVE]        |                  |
+-----------------------------------+
```

### 5.2 Adjust Positions in `src/ui/screens.c`

Move status indicators to top-right corner:

```c
// WiFi indicator (top right area)
lv_obj_set_pos(obj, 290, 30);  // Adjusted position

// SignalK indicator (below WiFi)
lv_obj_set_pos(obj, 290, 60);  // Adjusted position

// LIVE/STALE indicator (left side, unchanged)
lv_obj_set_pos(obj, 165, 140);
```

---

## Step 6: Build and Test

### 6.1 Kill Any Running Monitors

```powershell
taskkill /F /IM python.exe 2>$null
Start-Sleep -Seconds 2
```

### 6.2 Build Firmware

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

### 6.3 Upload and Monitor

```powershell
pio run -e esp32-s3-devkitc-1 -t upload
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

### 6.4 Test Scenarios

| Test | Expected Result |
|------|-----------------|
| Boot with WiFi available | WiFi shows bars, then SK OK |
| Disconnect WiFi | WiFi shows "----" (red), SK shows "--" (red) |
| Reconnect WiFi | WiFi shows bars, SK reconnects |
| SignalK data flowing | LIVE indicator green, values update |
| No SignalK data for 10s | OLD indicator orange |
| No SignalK data for 30s | STALE indicator red |

**Verification**:
- All test scenarios pass
- Display updates without excessive flickering
- Memory usage stable

---

## Step 7: Git Commit and Tag

### 7.1 Commit Changes

```powershell
cd C:\Users\ian\projects\OpenRemote
git add -A
git commit -m "Phase 8: UI polish with WiFi/SignalK status indicators and optimized refresh"
```

### 7.2 Tag Release

```powershell
git tag -a v0.8.0 -m "Release v0.8.0: UI Polish and Status Indicators"
```

**Verification**:
- `git log --oneline` shows commit
- `git tag` shows `v0.8.0`

---

## Success Criteria Summary

Phase 8 is complete when:

1. ✓ "SOG" label added to speed panel
2. ✓ WiFi signal strength indicator displays correctly
3. ✓ SignalK connection status indicator works
4. ✓ Display refresh optimized (60s full refresh interval)
5. ✓ All indicators update appropriately for connection states
6. ✓ Firmware builds and uploads successfully
7. ✓ No memory leaks or performance degradation
8. ✓ All changes committed and tagged `v0.8.0`

---

## Final Screen Layout

```
+------------------+-------------+-------------------+
|                  |             |    DEPTH   WiFi ##|
|    WIND DIAL     |    SOG      |    12.5 m   SK OK|
|   (AWA/TWD)      |   2.0 kts   |                   |
|                  |             |    COG   HDG      |
|   AWS: 10.0 kt   |             |   046°   044°     |
|                  |             |                   |
|                  |             |   [LIVE]          |
+------------------+-------------+-------------------+
```

---

## Files Modified/Created

| File | Purpose |
|------|---------|
| `src/ui/screens.h` | Add new object pointers |
| `src/ui/screens.c` | Add SOG label, WiFi icon, SignalK icon |
| `src/instrument_data.cpp` | Update WiFi/SignalK indicators |
| `include/config.h` | Add refresh timing constants |
| `src/main.cpp` | Optimize refresh logic |
| `docs/plans/phase8_ui_polish.md` | This plan |

---

## Troubleshooting

### WiFi Indicator Not Updating

1. Verify `wifiManager.isConnected()` works
2. Check `objects.ui_wifi_icon` is not NULL
3. Ensure `instrumentDataUpdateUI()` is being called

### SignalK Indicator Wrong State

1. Verify `signalkClient.isConnected()` returns correctly
2. Check state enum values match
3. Verify color hex codes are correct format

### Display Still Flickering

1. Increase `DISPLAY_FULL_REFRESH_INTERVAL_MS` (try 120000)
2. Check `displayWindow()` is being used for partial updates
3. Verify LVGL invalidation is correct

### Memory Issues

1. Check heap in serial output
2. Ensure no memory leaks from text operations
3. Verify string buffers are sized correctly

---

## Next Steps

Once Phase 8 is complete and approved:

- **Phase 9**: Advanced Features
  - Multiple display screens (swipe/button to switch)
  - Night mode (inverted colors)
  - Anchor alarm display
  - Battery voltage display (if available)
  - OTA firmware updates

---

**End of Phase 8 Plan**
