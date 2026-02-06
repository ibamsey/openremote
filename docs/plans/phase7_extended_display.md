# Phase 7: Extended Instrument Display - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Extend the marine instrument UI to display additional data (depth, COG, heading) in the unused screen area, and add data staleness indicators for improved usability.

**Project Location**: `C:\Users\ian\projects\OpenRemote`

**Builds On**: Phase 6 (Marine Instrument UI) - Wind dial and SOG are working.

**Success Criteria**:
- Depth displayed in the right panel
- COG (Course Over Ground) displayed
- Heading displayed
- Data staleness indicators show when data is old (>30 seconds)
- UI updates smoothly without flicker
- All existing functionality (wind, SOG) continues working
- No memory leaks or performance degradation
- Code is maintainable

**Estimated Time**: 2-3 hours

---

## Current Screen Layout Analysis

```
+------------------+-------------+-------------------+
|                  |             |                   |
|    WIND DIAL     |    SOG      |    UNUSED AREA    |
|   (272 x 272)    | (180 x 272) |   (340 x 272)     |
|    x: 0-272      | x: 272-452  |   x: 452-792      |
|                  |             |                   |
|   - AWA pointer  |   XX.X kts  |   <- PHASE 7      |
|   - TWD pointer  |             |                   |
|   - AWS display  |             |                   |
|                  |             |                   |
+------------------+-------------+-------------------+
```

**Available Space**: 340px width x 272px height (right side)

---

## Prerequisites

### Phase 6 Completion
- Wind dial displaying AWS and wind angles
- SOG panel working
- Instrument data handler processing SignalK data
- Git repository with `v0.6.0` tag

### Data Already Available
From SignalK subscriptions (already captured in `instrument_data.cpp`):
- `depth_meters` - Depth below transducer
- `cog_degrees` - Course over ground
- `heading_degrees` - True heading
- `latitude`, `longitude` - Position

---

## Step 1: Extend `screens.h` with New UI Object Pointers

### 1.1 Update `src/ui/screens.h`

**File**: `OpenRemote/src/ui/screens.h`

**Action**: Add new object pointers to the `objects_t` structure for the extended display elements:

```c
typedef struct _objects_t {
    lv_obj_t *main;
    lv_obj_t *wind_display_container;
    lv_obj_t *awd_indicator;
    lv_obj_t *dial;
    lv_obj_t *ui_aws;
    lv_obj_t *obj0;              // SOG container
    lv_obj_t *ui_sog;
    lv_obj_t *obj1;              // "kts" label
    // Phase 7: Extended display elements
    lv_obj_t *extended_container; // Right side container
    lv_obj_t *ui_depth;           // Depth value label
    lv_obj_t *ui_depth_label;     // "DEPTH" label
    lv_obj_t *ui_depth_unit;      // "m" label
    lv_obj_t *ui_cog;             // COG value label
    lv_obj_t *ui_cog_label;       // "COG" label
    lv_obj_t *ui_heading;         // Heading value label
    lv_obj_t *ui_heading_label;   // "HDG" label
    lv_obj_t *ui_status;          // Status/staleness indicator
} objects_t;
```

**Verification**:
- `screens.h` compiles without errors

---

## Step 2: Create Extended Display Panel in `screens.c`

### 2.1 Update `src/ui/screens.c`

**File**: `OpenRemote/src/ui/screens.c`

**Action**: Add the extended display panel creation code in `create_screen_main()` after the SOG panel. The panel will contain:
- **Depth display** (large, prominent)
- **COG display** (medium)
- **Heading display** (medium)
- **Status indicator** (small, for data staleness)

**Layout within 340x272 area**:
```
+-------------------+
|      DEPTH        |
|      12.5 m       |   (Top section: ~90px)
+-------------------+
|   COG  |   HDG    |
|  123°  |   145°   |   (Middle section: ~90px)
+-------------------+
|     STATUS        |
|  Data OK / STALE  |   (Bottom section: ~90px)
+-------------------+
```

**Code to add** (after the existing `obj1` "kts" label block):

```c
        // Phase 7: Extended display container (right side)
        {
            lv_obj_t *obj = lv_obj_create(parent_obj);
            objects.extended_container = obj;
            lv_obj_set_pos(obj, 452, 0);
            lv_obj_set_size(obj, 340, 272);
            lv_obj_set_style_bg_color(obj, lv_color_hex(0xffffffff), LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_border_width(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_pad_all(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_set_style_radius(obj, 0, LV_PART_MAIN | LV_STATE_DEFAULT);
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
            {
                lv_obj_t *parent_obj = obj;
                
                // Depth value (large, rotated for portrait display)
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_depth = obj;
                    lv_obj_set_pos(obj, 70, 60);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &ui_font_oswald85_semi_bold, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "--.-");
                }
                
                // Depth label
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_depth_label = obj;
                    lv_obj_set_pos(obj, 45, 25);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &lv_font_montserrat_18, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "DEPTH");
                }
                
                // Depth unit
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_depth_unit = obj;
                    lv_obj_set_pos(obj, 140, 55);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &lv_font_montserrat_18, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "m");
                }
                
                // COG value
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_cog = obj;
                    lv_obj_set_pos(obj, 70, 170);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &ui_font_oswald48_semi_bold, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "---");
                }
                
                // COG label
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_cog_label = obj;
                    lv_obj_set_pos(obj, 45, 152);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "COG");
                }
                
                // Heading value
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_heading = obj;
                    lv_obj_set_pos(obj, 70, 260);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &ui_font_oswald48_semi_bold, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff000000), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "---");
                }
                
                // Heading label
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_heading_label = obj;
                    lv_obj_set_pos(obj, 45, 242);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff555555), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "HDG");
                }
                
                // Status indicator (bottom)
                {
                    lv_obj_t *obj = lv_label_create(parent_obj);
                    objects.ui_status = obj;
                    lv_obj_set_pos(obj, 165, 140);
                    lv_obj_set_size(obj, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
                    lv_obj_set_style_text_font(obj, &lv_font_montserrat_14, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_text_color(obj, lv_color_hex(0xff008800), LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_obj_set_style_transform_rotation(obj, 2700, LV_PART_MAIN | LV_STATE_DEFAULT);
                    lv_label_set_text(obj, "DATA OK");
                }
            }
        }
```

**Verification**:
- `screens.c` compiles without errors
- New objects declared in `screens.h` match those created in `screens.c`

---

## Step 3: Update Instrument Data Handler

### 3.1 Update `src/instrument_data.cpp`

**File**: `OpenRemote/src/instrument_data.cpp`

**Action**: Add UI update code for the new elements in `instrumentDataUpdateUI()`:

```cpp
// Add after existing SOG update code:

// ====================================================================
// Update Extended Display (Depth, COG, Heading)
// ====================================================================

// Depth display
if (_instrument_data.depth_valid) {
    if (objects.ui_depth != nullptr) {
        char depth_str[8];
        snprintf(depth_str, sizeof(depth_str), "%5.1f", _instrument_data.depth_meters);
        lv_label_set_text(objects.ui_depth, depth_str);
    }
}

// COG display
if (_instrument_data.nav_valid) {
    if (objects.ui_cog != nullptr) {
        char cog_str[8];
        snprintf(cog_str, sizeof(cog_str), "%03.0f°", _instrument_data.cog_degrees);
        lv_label_set_text(objects.ui_cog, cog_str);
    }
    
    // Heading display
    if (objects.ui_heading != nullptr) {
        char hdg_str[8];
        snprintf(hdg_str, sizeof(hdg_str), "%03.0f°", _instrument_data.heading_degrees);
        lv_label_set_text(objects.ui_heading, hdg_str);
    }
}

// ====================================================================
// Update Status Indicator (Data Staleness)
// ====================================================================
if (objects.ui_status != nullptr) {
    unsigned long age = millis() - _instrument_data.last_update;
    bool any_valid = _instrument_data.wind_valid || _instrument_data.nav_valid || _instrument_data.depth_valid;
    
    if (!any_valid || age > 30000) {
        // Data is stale (>30 seconds old) or no data
        lv_label_set_text(objects.ui_status, "NO DATA");
        lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xffcc0000), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else if (age > 10000) {
        // Data is getting old (>10 seconds)
        lv_label_set_text(objects.ui_status, "DATA OLD");
        lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xffcc8800), LV_PART_MAIN | LV_STATE_DEFAULT);
    } else {
        // Data is fresh
        lv_label_set_text(objects.ui_status, "DATA OK");
        lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xff008800), LV_PART_MAIN | LV_STATE_DEFAULT);
    }
}
```

### 3.2 Update Logging in `instrumentDataUpdateUI()`

**Action**: Update the periodic log to include new data:

```cpp
// Update the logging section:
if (ui_changed && now - _last_ui_update > 5000) {
    _last_ui_update = now;
    Serial.printf("[INSTRUMENTS] AWS: %.1f kt, AWA: %.0f°, SOG: %.1f kt, COG: %.0f°, HDG: %.0f°, Depth: %.1f m\n",
        _instrument_data.aws_knots, 
        _instrument_data.awa_degrees,
        _instrument_data.sog_knots,
        _instrument_data.cog_degrees,
        _instrument_data.heading_degrees,
        _instrument_data.depth_meters);
}
```

**Verification**:
- `instrument_data.cpp` compiles
- No errors related to new UI objects

---

## Step 4: Handle Uninitialized Labels

### 4.1 Update `instrumentDataUpdateUI()` to Initialize Labels on First Display

**Action**: Add initial value display when data first becomes valid:

```cpp
// At the start of instrumentDataUpdateUI(), add static tracking:
static bool depth_shown = false;
static bool cog_shown = false;
static bool heading_shown = false;

// For depth:
if (!depth_shown && _instrument_data.depth_valid && objects.ui_depth != nullptr) {
    depth_shown = true;
    // First valid data - update immediately
}

// Similar for COG and Heading
```

This ensures labels show "--.-" until real data arrives, then update.

---

## Step 5: Build and Test

### 5.1 Kill Any Running Monitors

```powershell
taskkill /F /IM python.exe 2>$null
Start-Sleep -Seconds 2
```

### 5.2 Build Firmware

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Expected**:
- Build succeeds
- No errors related to new UI elements

### 5.3 Upload Firmware

```powershell
pio run -e esp32-s3-devkitc-1 -t upload
```

### 5.4 Monitor Serial Output

```powershell
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

**Expected Serial Output**:
```
[INSTRUMENTS] AWS: 7.0 kt, AWA: 29°, SOG: 4.5 kt, COG: 15°, HDG: 20°, Depth: 8.5 m
```

### 5.5 Verify Display

**Expected on E-Paper Display**:
- Left: Wind dial with AWA/TWD markers, AWS value
- Center: SOG panel (black background, white text)
- Right: Extended panel with:
  - Depth value (large)
  - COG value (medium)
  - Heading value (medium)
  - Status indicator (green "DATA OK" or red "NO DATA")

**Verification**:
- All values display correctly
- Status indicator reflects data freshness
- Partial updates work (wind dial, SOG, extended panel update independently)

---

## Step 6: Git Commit and Tag

### 6.1 Commit Changes

```powershell
cd C:\Users\ian\projects\OpenRemote
git add -A
git commit -m "Phase 7: Extended instrument display with depth, COG, heading, and status indicator"
```

### 6.2 Tag Release

```powershell
git tag -a v0.7.0 -m "Release v0.7.0: Extended Instrument Display"
```

**Verification**:
- `git log --oneline` shows commit
- `git tag` shows `v0.7.0`

---

## Success Criteria Summary

Phase 7 is complete when:

1. ✓ `screens.h` extended with new object pointers
2. ✓ `screens.c` creates extended display panel with depth, COG, heading, status
3. ✓ `instrument_data.cpp` updates all new UI elements
4. ✓ Data staleness indicator shows appropriate status
5. ✓ Firmware builds and uploads successfully
6. ✓ E-paper displays all instrument data correctly
7. ✓ Partial updates work efficiently
8. ✓ No memory leaks or performance issues
9. ✓ All changes committed and tagged `v0.7.0`

---

## Final Screen Layout

```
+------------------+-------------+-------------------+
|                  |             |    DEPTH          |
|    WIND DIAL     |    SOG      |    12.5 m         |
|   (272 x 272)    | (180 x 272) |                   |
|                  |             |    COG   HDG      |
|   AWA pointer    |   4.5 kts   |   123°   145°     |
|   TWD pointer    |             |                   |
|   AWS: 12.5      |             |   [DATA OK]       |
|                  |             |                   |
+------------------+-------------+-------------------+
     Wind             Speed          Navigation
```

---

## Files Modified/Created

| File | Purpose |
|------|---------|
| `src/ui/screens.h` | Add new object pointers |
| `src/ui/screens.c` | Create extended display panel |
| `src/instrument_data.cpp` | Update new UI elements |
| `docs/plans/phase7_extended_display.md` | This plan |

---

## Troubleshooting

### New Labels Not Appearing

1. Check object pointers are not NULL before use
2. Verify positions are within the container bounds
3. Check font is available (`ui_font_oswald48_semi_bold`, etc.)
4. Ensure rotation is correct (2700 = 270° for portrait)

### Status Indicator Wrong Color

1. Verify `last_update` is being set correctly
2. Check threshold values (10000ms, 30000ms)
3. Ensure color hex values are correct format (0xffRRGGBB)

### Partial Updates Not Working

1. Each panel should update independently
2. Use `lv_obj_invalidate()` only on changed objects
3. E-paper may need full refresh occasionally (already handled)

### Memory Issues

1. Check heap usage in serial output
2. Ensure no memory leaks from string operations
3. Verify LVGL buffers are sufficient

---

## Next Steps

Once Phase 7 is complete and approved:

- **Phase 8**: UI Polish and Refinements
  - Improve layout aesthetics
  - Add unit toggles (meters/feet, °T/°M)
  - Add WiFi/SignalK status icons
  - Consider battery level indicator if available
  - Optimize refresh rates for e-paper

---

**End of Phase 7 Plan**
