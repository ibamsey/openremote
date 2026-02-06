# Phase 4: Display Integration - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Integrate the 5.79" E-paper display with LVGL graphics library and verify basic display functionality before adding marine UI components.

**Project Location**: `C:\Users\ian\projects\OpenRemote`

**Builds On**: Phase 3 - Application structure with WiFi module

**Success Criteria**:
- E-paper display initializes correctly
- LVGL renders to display
- Basic test screen displays (text, shapes)
- Display refresh works
- No interference with WiFi connectivity
- Heap memory stable

**Estimated Time**: 2-3 hours

---

## Prerequisites

### Phase 3 Completion
- WiFi manager module working
- Clean application architecture
- Git tag v0.3.0 created

### Hardware
- ESP32-S3-DevKitC-1 connected via USB
- CrowPanel 5.79" E-paper display connected
- Display specifications:
  - Resolution: 792 x 272 pixels
  - Color depth: 1-bit (black/white)
  - Controller: SSD1683
  - Interface: SPI

### Reference Files
From `5.79-inch-E-ink-dashboard-with-LVGL-9`:
- `include/lv_conf.h` - LVGL configuration
- `src/main.cpp` - Display initialization code
- `src/ui/` - EEZ Studio generated UI (for later)

---

## Step 1: Add Library Dependencies

### 1.1 Update platformio.ini

**File**: `OpenRemote/platformio.ini`

**Action**: Add LVGL and GxEPD2 library dependencies:

```ini
; PlatformIO Project Configuration File
; OpenRemote - ESP32 Marine Display Project
;
; Phase 4: Display Integration

[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino

; Memory configuration for ESP32-S3 with PSRAM
board_build.arduino.memory_type = qio_opi
board_build.flash_mode = qio
board_build.psram_type = opi
board_upload.flash_size = 8MB
board_upload.maximum_size = 8388608

; Library dependencies
lib_deps =
    lvgl/lvgl@^9.2.0
    zinggjm/GxEPD2@^1.5.9

; Build flags
build_flags = 
    -I include
    -D CORE_DEBUG_LEVEL=1
    -D LV_CONF_INCLUDE_SIMPLE
    -O2

; Include src subdirectories
build_src_filter = +<*> +<wifi/> +<display/>

; Enable PSRAM
board_build.extra_flags = 
    -DBOARD_HAS_PSRAM

; Serial monitor
monitor_speed = 115200

; Project settings
[platformio]
default_envs = esp32-s3-devkitc-1
```

### 1.2 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add platformio.ini
git commit -m "Add LVGL and GxEPD2 library dependencies"
```

---

## Step 2: Add LVGL Configuration

### 2.1 Copy lv_conf.h

**Action**: Copy LVGL configuration from reference project:

```powershell
Copy-Item "C:\Users\ian\projects\crowPanelWeather\5.79-inch-E-ink-dashboard-with-LVGL-9\include\lv_conf.h" "C:\Users\ian\projects\OpenRemote\include\lv_conf.h"
```

### 2.2 Verify Key Settings

**File**: `OpenRemote/include/lv_conf.h`

Ensure these critical settings:

```c
// Enable LVGL
#if 1 /*Set it to "1" to enable content*/

// E-paper is 1-bit color depth
#define LV_COLOR_DEPTH 1

// Use standard C library
#define LV_USE_STDLIB_MALLOC    LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING    LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF   LV_STDLIB_CLIB

// Display refresh period
#define LV_DEF_REFR_PERIOD  33      /*[ms]*/

// No OS (we manage ourselves)
#define LV_USE_OS   LV_OS_NONE

// Software rendering
#define LV_USE_DRAW_SW 1

// Enable label widget
#define LV_USE_LABEL 1

// Enable fonts
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14
```

### 2.3 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add include/lv_conf.h
git commit -m "Add LVGL configuration for e-paper display"
```

---

## Step 3: Create Display Manager Module

### 3.1 Create Display Header

**File**: `OpenRemote/include/display_manager.h`

```cpp
/*
 * Display Manager Module
 * 
 * Handles E-paper display initialization and LVGL integration
 */

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include "lvgl.h"

// Display dimensions
#define DISPLAY_WIDTH 792
#define DISPLAY_HEIGHT 272

// ============================================================================
// Display Manager Class
// ============================================================================

class DisplayManager {
public:
    DisplayManager();
    
    // Initialization
    bool begin();
    
    // Main loop handler (call lv_timer_handler)
    void loop();
    
    // Force display refresh
    void refresh();
    
    // Status
    bool isReady();
    bool isRefreshing();
    
    // Test functions
    void showTestScreen();
    void showStatusScreen(const char* status, const char* ip = nullptr);
    
    // Clear display
    void clear();

private:
    bool _initialized;
    bool _refreshing;
    lv_display_t* _display;
    
    // Display buffer
    static uint8_t _buf1[];
    static uint8_t _buf2[];
    
    // Internal methods
    void initDisplay();
    void initLVGL();
    
    // LVGL callbacks (static for C compatibility)
    static void flushCallback(lv_display_t* disp, const lv_area_t* area, unsigned char* data);
    static uint32_t tickCallback();
};

// Global instance
extern DisplayManager displayManager;

#endif // DISPLAY_MANAGER_H
```

### 3.2 Create Display Implementation

**File**: `OpenRemote/src/display/display_manager.cpp`

```cpp
/*
 * Display Manager Implementation
 * 
 * E-paper display with LVGL integration
 */

#include "display_manager.h"
#include "config.h"

#define ENABLE_GxEPD2_GFX 0
#include <GxEPD2_BW.h>

// Global instance
DisplayManager displayManager;

// E-paper display instance (5.79" GDEY0579T93)
static GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> epd(
    GxEPD2_579_GDEY0579T93(EPD_CS_PIN, EPD_DC_PIN, EPD_RST_PIN, EPD_BUSY_PIN)
);

// Display buffer size (1-bit per pixel + 8 bytes header)
#define LVBUF_SIZE ((DISPLAY_WIDTH * DISPLAY_HEIGHT / 8) + 8)

// Static display buffers
uint8_t DisplayManager::_buf1[LVBUF_SIZE];
uint8_t DisplayManager::_buf2[LVBUF_SIZE];

// Static display manager reference for callbacks
static DisplayManager* _instance = nullptr;

// Screen complete flag
static volatile bool _screen_complete = false;

// ============================================================================
// DisplayManager Implementation
// ============================================================================

DisplayManager::DisplayManager() {
    _initialized = false;
    _refreshing = false;
    _display = nullptr;
    _instance = this;
}

bool DisplayManager::begin() {
    Serial.println("[Display] Initializing...");
    
    // Initialize display power
    pinMode(EPD_POWER_PIN, OUTPUT);
    digitalWrite(EPD_POWER_PIN, HIGH);
    Serial.println("[Display] Power enabled");
    delay(100);
    
    // Initialize e-paper
    initDisplay();
    
    // Initialize LVGL
    initLVGL();
    
    _initialized = true;
    Serial.println("[Display] Initialization complete");
    
    return true;
}

void DisplayManager::initDisplay() {
    Serial.println("[Display] Initializing SPI and e-paper...");
    
    // Initialize SPI (ESP32-S3 pins)
    SPI.begin(12, -1, 11, EPD_CS_PIN);  // SCK=12, MISO=-1, MOSI=11, CS=45
    
    // Initialize e-paper display
    epd.init(115200, true, 2, false);
    
    if (epd.pages() > 1) {
        delay(100);
    }
    
    delay(1000);
    Serial.println("[Display] E-paper initialized");
}

void DisplayManager::initLVGL() {
    Serial.println("[Display] Initializing LVGL...");
    
    // Initialize LVGL
    lv_init();
    
    // Set tick callback
    lv_tick_set_cb(tickCallback);
    
    // Create display
    _display = lv_display_create(DISPLAY_WIDTH, DISPLAY_HEIGHT);
    if (!_display) {
        Serial.println("[Display] ERROR: Failed to create LVGL display!");
        return;
    }
    
    // Set flush callback
    lv_display_set_flush_cb(_display, flushCallback);
    
    // Set display buffers (double buffering for partial updates)
    lv_display_set_buffers(_display, _buf1, _buf2, LVBUF_SIZE, LV_DISPLAY_RENDER_MODE_PARTIAL);
    
    Serial.println("[Display] LVGL initialized");
}

void DisplayManager::loop() {
    if (!_initialized) return;
    
    // Process LVGL tasks
    lv_timer_handler();
}

void DisplayManager::refresh() {
    if (!_initialized) return;
    
    _refreshing = true;
    _screen_complete = false;
    
    // Force redraw
    lv_obj_invalidate(lv_screen_active());
    
    // Wait for flush to complete
    while (!_screen_complete) {
        lv_timer_handler();
        delay(10);
    }
    
    _refreshing = false;
}

bool DisplayManager::isReady() {
    return _initialized;
}

bool DisplayManager::isRefreshing() {
    return _refreshing;
}

void DisplayManager::clear() {
    if (!_initialized) return;
    
    epd.clearScreen();
    Serial.println("[Display] Screen cleared");
}

void DisplayManager::showTestScreen() {
    if (!_initialized) return;
    
    Serial.println("[Display] Creating test screen...");
    
    // Get active screen
    lv_obj_t* scr = lv_screen_active();
    
    // Clear screen
    lv_obj_clean(scr);
    
    // Set white background
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    
    // Create title label
    lv_obj_t* title = lv_label_create(scr);
    lv_label_set_text(title, "OpenRemote Display Test");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(title, lv_color_black(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
    
    // Create info label
    lv_obj_t* info = lv_label_create(scr);
    lv_label_set_text_fmt(info, 
        "Display: %dx%d\n"
        "Color Depth: 1-bit\n"
        "Phase 4: Display Integration",
        DISPLAY_WIDTH, DISPLAY_HEIGHT);
    lv_obj_set_style_text_font(info, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(info, lv_color_black(), 0);
    lv_obj_align(info, LV_ALIGN_CENTER, 0, 0);
    
    // Create a simple rectangle border
    lv_obj_t* border = lv_obj_create(scr);
    lv_obj_set_size(border, DISPLAY_WIDTH - 20, DISPLAY_HEIGHT - 20);
    lv_obj_align(border, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_border_width(border, 2, 0);
    lv_obj_set_style_border_color(border, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(border, LV_OPA_TRANSP, 0);
    lv_obj_set_style_radius(border, 0, 0);
    lv_obj_move_background(border);
    
    Serial.println("[Display] Test screen created");
    
    // Refresh display
    refresh();
    
    Serial.println("[Display] Test screen displayed");
}

void DisplayManager::showStatusScreen(const char* status, const char* ip) {
    if (!_initialized) return;
    
    Serial.printf("[Display] Showing status: %s\n", status);
    
    // Get active screen
    lv_obj_t* scr = lv_screen_active();
    
    // Clear screen
    lv_obj_clean(scr);
    
    // Set white background
    lv_obj_set_style_bg_color(scr, lv_color_white(), 0);
    
    // Create title
    lv_obj_t* title = lv_label_create(scr);
    lv_label_set_text(title, "OpenRemote");
    lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
    lv_obj_set_style_text_color(title, lv_color_black(), 0);
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 20);
    
    // Create status label
    lv_obj_t* status_lbl = lv_label_create(scr);
    lv_label_set_text(status_lbl, status);
    lv_obj_set_style_text_font(status_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(status_lbl, lv_color_black(), 0);
    lv_obj_align(status_lbl, LV_ALIGN_CENTER, 0, -20);
    
    // Create IP label if provided
    if (ip) {
        lv_obj_t* ip_lbl = lv_label_create(scr);
        lv_label_set_text_fmt(ip_lbl, "IP: %s", ip);
        lv_obj_set_style_text_font(ip_lbl, &lv_font_montserrat_14, 0);
        lv_obj_set_style_text_color(ip_lbl, lv_color_black(), 0);
        lv_obj_align(ip_lbl, LV_ALIGN_CENTER, 0, 20);
    }
    
    // Create heap info
    lv_obj_t* heap_lbl = lv_label_create(scr);
    lv_label_set_text_fmt(heap_lbl, "Heap: %d bytes", ESP.getFreeHeap());
    lv_obj_set_style_text_font(heap_lbl, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(heap_lbl, lv_color_black(), 0);
    lv_obj_align(heap_lbl, LV_ALIGN_BOTTOM_MID, 0, -20);
    
    // Refresh display
    refresh();
}

// ============================================================================
// Static Callbacks
// ============================================================================

void DisplayManager::flushCallback(lv_display_t* disp, const lv_area_t* area, unsigned char* data) {
    int16_t width = area->x2 - area->x1 + 1;
    int16_t height = area->y2 - area->y1 + 1;
    
#if DEBUG_DISPLAY
    Serial.printf("[Display] Flush: x1=%d, y1=%d, x2=%d, y2=%d, w=%d, h=%d\n", 
                  area->x1, area->y1, area->x2, area->y2, width, height);
#endif
    
    // Draw image to e-paper (skip 8-byte header)
    epd.drawImage((uint8_t*)data + 8, area->x1, area->y1, width, height);
    
    // Tell LVGL flush is done
    lv_display_flush_ready(disp);
    
    // Check if this is the last (bottom-right) area
    if ((area->x1 + width == DISPLAY_WIDTH) && (area->y1 + height == DISPLAY_HEIGHT)) {
        _screen_complete = true;
#if DEBUG_DISPLAY
        Serial.println("[Display] Screen refresh complete");
#endif
    }
}

uint32_t DisplayManager::tickCallback() {
    return millis();
}
```

### 3.3 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add include/display_manager.h src/display/display_manager.cpp
git commit -m "Add display manager module

- DisplayManager class for e-paper/LVGL
- E-paper initialization (GxEPD2)
- LVGL integration with flush callback
- Test screen and status screen functions
- Double-buffered partial updates"
```

---

## Step 4: Update Configuration

### 4.1 Update config.h

**File**: `OpenRemote/include/config.h`

**Action**: Ensure display pins are defined (should already be there from Phase 3):

```cpp
// ============================================================================
// Display Configuration
// ============================================================================

#define DISPLAY_WIDTH 792
#define DISPLAY_HEIGHT 272
#define DISPLAY_UPDATE_INTERVAL_MS 5000

// E-Paper pin assignments (CrowPanel 5.79")
#define EPD_CS_PIN 45
#define EPD_DC_PIN 46
#define EPD_RST_PIN 47
#define EPD_BUSY_PIN 48
#define EPD_POWER_PIN 7

// SPI pins
#define EPD_SCK_PIN 12
#define EPD_MOSI_PIN 11
```

---

## Step 5: Update Main Application

### 5.1 Modify main.cpp

**File**: `OpenRemote/src/main.cpp`

**Action**: Integrate display manager:

```cpp
/*
 * OpenRemote - Marine Instrument Display
 * 
 * Phase 4: Display Integration
 * 
 * Main entry point with WiFi and Display modules.
 */

#include <Arduino.h>
#include "config.h"
#include "wifi_manager.h"
#include "display_manager.h"

// ============================================================================
// Application State
// ============================================================================

unsigned long boot_time = 0;
bool display_initialized = false;

// ============================================================================
// WiFi Callbacks
// ============================================================================

void onWiFiStateChange(WiFiConnectionState state, const char* message) {
    switch (state) {
        case WIFI_STATE_CONNECTED:
            Serial.println("\n✓ WiFi Connected");
            Serial.printf("  IP: %s\n", wifiManager.getIP().toString().c_str());
            Serial.printf("  RSSI: %d dBm\n\n", wifiManager.getRSSI());
            
            // Update display with connection status
            if (display_initialized) {
                displayManager.showStatusScreen("WiFi Connected", 
                    wifiManager.getIP().toString().c_str());
            }
            break;
            
        case WIFI_STATE_DISCONNECTED:
            Serial.println("\n✗ WiFi Disconnected\n");
            if (display_initialized) {
                displayManager.showStatusScreen("WiFi Disconnected");
            }
            break;
            
        case WIFI_STATE_RECONNECTING:
            Serial.println("\n⟳ WiFi Reconnecting...\n");
            break;
            
        case WIFI_STATE_ERROR:
            Serial.printf("\n⚠ WiFi Error: %s\n\n", message);
            if (display_initialized) {
                displayManager.showStatusScreen(message);
            }
            break;
            
        default:
            break;
    }
}

// ============================================================================
// Setup
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    boot_time = millis();
    
    Serial.println("\n========================================");
    Serial.println("  OpenRemote - Marine Instrument Display");
    Serial.println("  Phase 4: Display Integration");
    Serial.println("========================================\n");
    
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.println();
    
    // Initialize display FIRST (before WiFi)
    Serial.println("[INIT] Starting display...");
    if (displayManager.begin()) {
        display_initialized = true;
        Serial.println("[INIT] Display ready!");
        
        // Show test screen
        displayManager.showTestScreen();
        delay(3000);  // Show test screen for 3 seconds
        
        // Show initializing status
        displayManager.showStatusScreen("Initializing WiFi...");
    } else {
        Serial.println("[INIT] Display initialization failed!");
    }
    
    Serial.printf("Heap after display: %d bytes\n", ESP.getFreeHeap());
    
    // Initialize WiFi
    Serial.println("[INIT] Starting WiFi...");
    wifiManager.setConnectionCallback(onWiFiStateChange);
    wifiManager.begin();
    
    if (wifiManager.isConnected()) {
        Serial.println("[INIT] WiFi ready!");
    } else {
        Serial.println("[INIT] WiFi will reconnect in background");
    }
    
    // TODO: Phase 5 - Initialize SignalK client
    
    Serial.printf("Heap after WiFi: %d bytes\n", ESP.getFreeHeap());
    Serial.println("\n[INIT] Setup complete\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    static unsigned long last_status = 0;
    static unsigned long last_display_update = 0;
    unsigned long now = millis();
    
    // Handle WiFi
    wifiManager.loop();
    
    // Handle display (LVGL timer)
    if (display_initialized) {
        displayManager.loop();
    }
    
    // Periodic status (every 30 seconds)
    if (now - last_status >= 30000) {
        last_status = now;
        
        unsigned long uptime = (now - boot_time) / 1000;
        Serial.printf("[APP] Uptime: %lu s, Heap: %d/%d, WiFi: %s, Display: %s\n",
            uptime,
            ESP.getFreeHeap(),
            ESP.getMinFreeHeap(),
            wifiManager.isConnected() ? "Connected" : "Disconnected",
            display_initialized ? "Ready" : "Failed");
    }
    
    // Periodic display update (every 5 minutes) - just refresh current content
    if (display_initialized && (now - last_display_update >= 300000)) {
        last_display_update = now;
        
        // Update status screen with current info
        if (wifiManager.isConnected()) {
            displayManager.showStatusScreen("WiFi Connected",
                wifiManager.getIP().toString().c_str());
        }
    }
    
    // TODO: Phase 5 - Handle SignalK data
    
    delay(5);  // Small delay for stability
}
```

### 5.2 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add src/main.cpp
git commit -m "Integrate display manager into main application

- Display initialized before WiFi
- Test screen shown on boot
- Status screen shows WiFi state
- Display manager loop called in main loop
- Periodic status updates"
```

---

## Step 6: Build and Test

### 6.1 Create Display Directory

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
New-Item -ItemType Directory -Path src\display -Force
```

### 6.2 Build

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Expected**: Build succeeds with no errors

**Possible Issues**:
- Missing lv_conf.h settings - verify copied correctly
- Library version conflicts - check lib_deps
- Memory issues - check heap usage

### 6.3 Upload and Test

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1 -t upload
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

**Expected Output**:
```
========================================
  OpenRemote - Marine Instrument Display
  Phase 4: Display Integration
========================================

Free Heap: XXXXX bytes

[INIT] Starting display...
[Display] Initializing...
[Display] Power enabled
[Display] Initializing SPI and e-paper...
[Display] E-paper initialized
[Display] Initializing LVGL...
[Display] LVGL initialized
[Display] Initialization complete
[INIT] Display ready!
[Display] Creating test screen...
[Display] Test screen created
[Display] Flush: x1=0, y1=0, ...
[Display] Screen refresh complete
[Display] Test screen displayed
Heap after display: XXXXX bytes
[INIT] Starting WiFi...
...
```

**Visual Verification**:
- E-paper should show "OpenRemote Display Test" title
- Display resolution info shown
- Border rectangle visible
- After 3 seconds, status screen with WiFi status

---

## Step 7: Verify Functionality

### 7.1 Test Checklist

- [ ] E-paper powers on (not blank)
- [ ] Test screen renders correctly
- [ ] Text is readable
- [ ] Status screen updates after WiFi connects
- [ ] No crashes or watchdog resets
- [ ] Heap memory stable (check serial output)
- [ ] WiFi still works (connects successfully)

### 7.2 Common Issues

| Issue | Solution |
|-------|----------|
| Blank display | Check power pin (GPIO 7), SPI pins |
| Garbled display | Verify display model in GxEPD2 |
| LVGL crash | Check lv_conf.h settings, buffer size |
| Out of memory | Reduce buffer size, check PSRAM |
| WiFi interference | Ensure SPI not conflicting |

---

## Step 8: Git Tag and Cleanup

### 8.1 Final Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add -A
git commit -m "Phase 4 verified: Display working with LVGL

- E-paper display initializes correctly
- LVGL renders test screen and status
- WiFi still connects properly
- Heap memory stable
- Ready for Phase 5 (SignalK)"
```

### 8.2 Create Tag

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git tag -a v0.4.0 -m "Phase 4 Complete: Display Integration

Features:
- DisplayManager module for e-paper/LVGL
- Test screen with title, info, border
- Status screen with WiFi state
- Double-buffered partial updates
- Integrated with WiFi callbacks

Tested: Display renders, WiFi works, heap stable"
```

---

## Success Criteria Checklist

- [ ] `include/lv_conf.h` configured for e-paper
- [ ] `include/display_manager.h` created
- [ ] `src/display/display_manager.cpp` implemented
- [ ] `src/main.cpp` integrates display
- [ ] `platformio.ini` has LVGL and GxEPD2 deps
- [ ] Build succeeds
- [ ] Test screen displays correctly
- [ ] Status screen shows WiFi state
- [ ] WiFi still connects
- [ ] Heap stable (no memory leak)
- [ ] Git commits at each step
- [ ] Git tag v0.4.0 created

---

## Files Modified/Created

| File | Purpose |
|------|---------|
| `platformio.ini` | Add library dependencies |
| `include/lv_conf.h` | LVGL configuration |
| `include/display_manager.h` | Display module header |
| `src/display/display_manager.cpp` | Display implementation |
| `src/main.cpp` | Integrate display |
| `docs/plans/phase4_display_integration.md` | This plan |

---

## Next Steps (Phase 5)

After Phase 4 is complete:

- **Phase 5**: SignalK Client Integration
  - WebSocket client for SignalK server
  - Subscribe to marine data
  - Parse JSON messages
  - Update UI with real data

---

## Reference Code

### E-paper Display Setup (from reference project)

```cpp
// Display instance
GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> display(
    GxEPD2_579_GDEY0579T93(45, 46, 47, 48)  // CS, DC, RST, BUSY
);

// LVGL flush callback
void my_disp_flush(lv_display_t *disp, const lv_area_t *area, unsigned char *data) {
    int16_t width = area->x2 - area->x1 + 1;
    int16_t height = area->y2 - area->y1 + 1;
    
    display.drawImage((uint8_t *)data + 8, area->x1, area->y1, width, height);
    lv_display_flush_ready(disp);
}
```

---

**End of Phase 4 Plan**
