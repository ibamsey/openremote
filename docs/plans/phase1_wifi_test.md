# Phase 1: Minimal WiFi Test - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Create a minimal, standalone WiFi test firmware that establishes a reliable WiFi connection with comprehensive logging and testing capabilities.

**Project Location**: All new code will be created in the **OpenRemote** workspace folder (`C:\Users\ian\projects\OpenRemote`). This is a fresh project built from scratch, using the existing `5.79-inch-E-ink-dashboard-with-LVGL-9` project as a reference for proven patterns.

**Success Criteria**:
- WiFi connects within 15 seconds on cold boot
- Connection persists for 5+ minutes without drops
- Serial output shows structured connection logs
- RSSI > -70 dBm when connected
- IP address obtained via DHCP
- Code compiles and runs without errors

**Estimated Time**: 2-3 hours

---

## Prerequisites

### Hardware
- ESP32-S3-DevKitC-1 connected via USB
- Access to target WiFi network (OpenPlotter or test network)
- USB cable for serial communication

### Software
- PlatformIO installed (VS Code extension or CLI)
- Serial monitor access (115200 baud)
- Target WiFi network credentials

### Network Requirements
- 2.4 GHz WiFi network (ESP32 doesn't support 5 GHz)
- WPA2-PSK security (recommended)
- Visible SSID (not hidden)
- Fixed channel preferred (1, 6, or 11)

### Reference Code
- `5.79-inch-E-ink-dashboard-with-LVGL-9/test/wifi_test.cpp` - WiFi test patterns
- `5.79-inch-E-ink-dashboard-with-LVGL-9/docs/wifi_test_results.md` - Proven WiFi configuration
- `5.79-inch-E-ink-dashboard-with-LVGL-9/platformio.ini` - Build configuration reference

---

## Step 1: Project Structure Setup

### 1.1 Create Project Directory Structure

**Location**: `C:\Users\ian\projects\OpenRemote`

Create the following directory structure in the OpenRemote workspace:

```
OpenRemote/
├── src/
│   └── main.cpp              # Phase 1 WiFi test firmware (NEW)
├── include/
│   └── README                 # Placeholder for headers
├── lib/
│   └── README                 # Placeholder for libraries
├── test/
│   └── README                 # Placeholder for tests
├── platformio.ini            # Build configuration (NEW)
└── docs/
    └── plans/
        └── phase1_wifi_test.md  # This file (already exists)
```

**Action**: Create the directory structure:

```powershell
cd C:\Users\ian\projects\OpenRemote

# Create directories
New-Item -ItemType Directory -Force -Path src
New-Item -ItemType Directory -Force -Path include
New-Item -ItemType Directory -Force -Path lib
New-Item -ItemType Directory -Force -Path test

# Create placeholder files
"# Include directory for header files" | Out-File -FilePath include\README -Encoding utf8
"# Library directory for custom libraries" | Out-File -FilePath lib\README -Encoding utf8
"# Test directory for unit tests" | Out-File -FilePath test\README -Encoding utf8
```

**Verification**: Directory structure exists in OpenRemote folder

### 1.2 Create platformio.ini

**File**: `OpenRemote/platformio.ini`

**Action**: Create the PlatformIO configuration file:

```ini
; PlatformIO Project Configuration File
; OpenRemote - ESP32 Marine Display Project
;
; Phase 1: WiFi Test Firmware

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

; Build flags
build_flags = 
    -I include
    -D CORE_DEBUG_LEVEL=3

; Enable PSRAM
board_build.extra_flags = 
    -DBOARD_HAS_PSRAM

; Serial monitor
monitor_speed = 115200

; Project settings
[platformio]
default_envs = esp32-s3-devkitc-1
```

**Action**: Create this file in `OpenRemote/platformio.ini`

**Verification**: 
- File exists at `OpenRemote/platformio.ini`
- PlatformIO recognizes the project

---

## Step 2: Create Minimal main.cpp

### 2.1 Create Basic File Structure

**File**: `OpenRemote/src/main.cpp`

**Action**: Create a new file with the following basic structure:

```cpp
/*
 * OpenRemote - Phase 1: WiFi Test Firmware
 * 
 * Purpose: Establish reliable WiFi connection with comprehensive logging
 * Project: OpenRemote (C:\Users\ian\projects\OpenRemote)
 * 
 * This is a minimal test firmware to verify WiFi connectivity
 * before adding display and UI components.
 */

#include <Arduino.h>
#include <WiFi.h>

// Configuration constants
#define SSID_NAME "OpenPlotter"
#define SSID_PASSWORD "12345678"
#define WIFI_CONNECT_TIMEOUT_MS 15000  // 15 seconds
#define STATUS_CHECK_INTERVAL_MS 10000  // Check status every 10 seconds

// Test state tracking
struct WiFiTestState {
    unsigned long boot_time;
    unsigned long scan_start_time;
    unsigned long connect_start_time;
    int attempt_count;
    bool connected;
    int8_t rssi;
    uint8_t channel;
    uint8_t bssid[6];
    bool bssid_captured;
    String last_error;
} test_state;

void setup() {
    // Initialize serial
    Serial.begin(115200);
    delay(1000);
    
    // Initialize test state
    test_state.boot_time = millis();
    test_state.attempt_count = 0;
    test_state.connected = false;
    test_state.bssid_captured = false;
    test_state.rssi = 0;
    test_state.channel = 0;
    memset(test_state.bssid, 0, 6);
    
    Serial.println("\n=== OpenRemote Phase 1: WiFi Test Firmware ===");
    Serial.println("Project: OpenRemote");
    Serial.println("Starting WiFi connection test...\n");
}

void loop() {
    // Status monitoring will go here
    delay(1000);
}
```

**Action**: Create this file at `OpenRemote/src/main.cpp`

**Verification**: 
- File exists at `OpenRemote/src/main.cpp`
- File compiles without errors: `pio run -e esp32-s3-devkitc-1`
- Serial output shows "=== OpenRemote Phase 1: WiFi Test Firmware ==="

---

## Step 3: Add Logging Functions

### 3.1 Implement Structured Logging

**File**: `OpenRemote/src/main.cpp`

**Action**: Add these logging functions after the `test_state` struct definition:

```cpp
// Logging helper functions
void log_event(const char* event, const char* details = "") {
    unsigned long elapsed = millis() - test_state.boot_time;
    Serial.printf("[WiFi][%08lu] %s", elapsed, event);
    if (strlen(details) > 0) {
        Serial.printf(" %s", details);
    }
    Serial.println();
}

void log_event_fmt(const char* event, const char* fmt, ...) {
    unsigned long elapsed = millis() - test_state.boot_time;
    char buffer[256];
    snprintf(buffer, sizeof(buffer), "[WiFi][%08lu] %s ", elapsed, event);
    Serial.print(buffer);
    va_list args;
    va_start(args, fmt);
    char msg[256];
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);
    Serial.println(msg);
}
```

**Action**: Add these functions to `OpenRemote/src/main.cpp` after the `test_state` struct.

**Verification**: 
- Code compiles
- No syntax errors

---

## Step 4: Implement WiFi Configuration

### 4.1 Add WiFi Configuration Function

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function before `setup()`:

```cpp
void configureWiFi() {
    log_event("INIT_START", "Configuring WiFi...");
    
    // Full reset - clear any previous state
    WiFi.disconnect(true, true);  // Clear NVS
    delay(500);
    WiFi.mode(WIFI_OFF);
    delay(1000);
    
    // Configure WiFi for station mode
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);           // Disable power saving for stability
    WiFi.setAutoReconnect(false);   // CRITICAL: Manual reconnect control
    WiFi.setAutoConnect(false);     // CRITICAL: No auto-connect interference
    WiFi.setHostname("OpenRemote-WiFi-Test");
    
    // Log configuration
    char config_msg[256];
    snprintf(config_msg, sizeof(config_msg), 
        "CONFIG mode=STA sleep=OFF autoReconnect=OFF autoConnect=OFF hostname=OpenRemote-WiFi-Test");
    log_event(config_msg);
    
    log_event("INIT_COMPLETE", "WiFi configured");
}
```

**Action**: Add this function to `OpenRemote/src/main.cpp`.

**Verification**: 
- Code compiles
- Function is callable from `setup()`

---

## Step 5: Implement Network Scanning

### 5.1 Add Network Scan Function

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function after `configureWiFi()`:

```cpp
bool scanNetworks() {
    log_event("SCAN_START", "Scanning for networks...");
    test_state.scan_start_time = millis();
    
    int n = WiFi.scanNetworks();
    unsigned long scan_duration = millis() - test_state.scan_start_time;
    
    char msg[128];
    snprintf(msg, sizeof(msg), "SCAN_DONE networks=%d duration=%lums", n, scan_duration);
    log_event(msg);
    
    if (n == 0) {
        log_event("SCAN_RESULT", "no_networks_found");
        return false;
    }
    
    // Log all found networks
    for (int i = 0; i < n; i++) {
        String ssid = WiFi.SSID(i);
        int8_t rssi = WiFi.RSSI(i);
        uint8_t* bssid = (uint8_t*)WiFi.BSSID(i);
        int channel = WiFi.channel(i);
        wifi_auth_mode_t auth = WiFi.encryptionType(i);
        
        const char* auth_str = "UNKNOWN";
        switch (auth) {
            case WIFI_AUTH_OPEN: auth_str = "OPEN"; break;
            case WIFI_AUTH_WEP: auth_str = "WEP"; break;
            case WIFI_AUTH_WPA_PSK: auth_str = "WPA-PSK"; break;
            case WIFI_AUTH_WPA2_PSK: auth_str = "WPA2-PSK"; break;
            case WIFI_AUTH_WPA_WPA2_PSK: auth_str = "WPA/WPA2-PSK"; break;
            case WIFI_AUTH_WPA2_WPA3_PSK: auth_str = "WPA2/WPA3-PSK"; break;
            case WIFI_AUTH_WPA3_PSK: auth_str = "WPA3-PSK"; break;
            default: auth_str = "UNKNOWN"; break;
        }
        
        char scan_msg[256];
        snprintf(scan_msg, sizeof(scan_msg), 
            "SCAN_RESULT ssid=%s rssi=%d channel=%d auth=%s bssid=%02X:%02X:%02X:%02X:%02X:%02X",
            ssid.c_str(), rssi, channel, auth_str,
            bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
        log_event(scan_msg);
        
        // Check if this is our target network
        if (ssid == SSID_NAME) {
            log_event("SCAN_RESULT", "target_found");
            test_state.rssi = rssi;
            test_state.channel = channel;
            memcpy(test_state.bssid, bssid, 6);
            test_state.bssid_captured = true;
            
            char target_msg[256];
            snprintf(target_msg, sizeof(target_msg),
                "TARGET_INFO ssid=%s rssi=%d channel=%d bssid=%02X:%02X:%02X:%02X:%02X:%02X",
                ssid.c_str(), rssi, channel,
                bssid[0], bssid[1], bssid[2], bssid[3], bssid[4], bssid[5]);
            log_event(target_msg);
        }
    }
    
    return test_state.bssid_captured;
}
```

**Action**: Add this function to `OpenRemote/src/main.cpp`.

**Verification**: 
- Code compiles
- Function returns `true` if target network found

---

## Step 6: Implement Connection Function

### 6.1 Add Connection Attempt Function

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function after `scanNetworks()`:

```cpp
bool attemptConnection() {
    test_state.attempt_count++;
    test_state.connect_start_time = millis();
    
    char msg[128];
    snprintf(msg, sizeof(msg), "CONNECT_START ssid=%s attempt=%d", SSID_NAME, test_state.attempt_count);
    log_event(msg);
    
    // Attempt connection
    if (test_state.bssid_captured) {
        char bssid_msg[256];
        snprintf(bssid_msg, sizeof(bssid_msg),
            "CONNECT_METHOD bssid_locked channel=%d bssid=%02X:%02X:%02X:%02X:%02X:%02X",
            test_state.channel,
            test_state.bssid[0], test_state.bssid[1], test_state.bssid[2],
            test_state.bssid[3], test_state.bssid[4], test_state.bssid[5]);
        log_event(bssid_msg);
        
        // BSSID-locked connection (faster, more reliable)
        WiFi.begin(SSID_NAME, SSID_PASSWORD, test_state.channel, test_state.bssid, true);
    } else {
        log_event("CONNECT_METHOD", "standard");
        // Standard connection (fallback)
        WiFi.begin(SSID_NAME, SSID_PASSWORD);
    }
    
    // Wait for connection with timeout
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(500);
        
        // Log status every 5 seconds
        if ((millis() - start) % 5000 < 500) {
            wl_status_t status = WiFi.status();
            const char* status_name = "UNKNOWN";
            switch (status) {
                case WL_IDLE_STATUS: status_name = "IDLE"; break;
                case WL_NO_SSID_AVAIL: status_name = "NO_SSID_AVAIL"; break;
                case WL_SCAN_COMPLETED: status_name = "SCAN_COMPLETED"; break;
                case WL_CONNECTED: status_name = "CONNECTED"; break;
                case WL_CONNECT_FAILED: status_name = "CONNECT_FAILED"; break;
                case WL_CONNECTION_LOST: status_name = "CONNECTION_LOST"; break;
                case WL_DISCONNECTED: status_name = "DISCONNECTED"; break;
            }
            char status_msg[128];
            snprintf(status_msg, sizeof(status_msg),
                "CONNECT_STATUS status=%d (%s) elapsed=%lums",
                status, status_name, millis() - start);
            log_event(status_msg);
        }
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        test_state.rssi = WiFi.RSSI();
        test_state.connected = true;
        unsigned long connect_duration = millis() - test_state.connect_start_time;
        
        char conn_msg[256];
        snprintf(conn_msg, sizeof(conn_msg),
            "CONNECT_SUCCESS duration=%lums attempts=%d rssi=%d ip=%s gateway=%s subnet=%s",
            connect_duration, test_state.attempt_count, test_state.rssi,
            WiFi.localIP().toString().c_str(),
            WiFi.gatewayIP().toString().c_str(),
            WiFi.subnetMask().toString().c_str());
        log_event(conn_msg);
        
        // Print full connection info
        Serial.println("\n=== WiFi CONNECTION SUCCESSFUL ===");
        Serial.printf("Connected to: %s\n", SSID_NAME);
        Serial.printf("IP Address: %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
        Serial.printf("Subnet Mask: %s\n", WiFi.subnetMask().toString().c_str());
        Serial.printf("DNS Server: %s\n", WiFi.dnsIP().toString().c_str());
        Serial.printf("Signal Strength: %d dBm\n", test_state.rssi);
        Serial.printf("Channel: %d\n", WiFi.channel());
        Serial.printf("MAC Address: %s\n", WiFi.macAddress().c_str());
        Serial.println("===================================\n");
        
        return true;
    } else {
        unsigned long duration = millis() - start;
        char fail_msg[128];
        snprintf(fail_msg, sizeof(fail_msg),
            "CONNECT_FAILED duration=%lums timeout=%dms",
            duration, WIFI_CONNECT_TIMEOUT_MS);
        log_event(fail_msg);
        test_state.last_error = "Connection timeout";
        return false;
    }
}
```

**Action**: Add this function to `OpenRemote/src/main.cpp`.

**Verification**: 
- Code compiles
- Function attempts connection and returns success/failure

---

## Step 7: Implement WiFi Event Handler

### 7.1 Add Event Handler

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function before `setup()`:

```cpp
void WiFiEvent(WiFiEvent_t event) {
    switch (event) {
        case ARDUINO_EVENT_WIFI_READY:
            log_event("EVENT=WIFI_READY");
            break;
            
        case ARDUINO_EVENT_WIFI_SCAN_DONE:
            log_event("EVENT=SCAN_DONE");
            break;
            
        case ARDUINO_EVENT_WIFI_STA_START:
            log_event("EVENT=STA_START");
            break;
            
        case ARDUINO_EVENT_WIFI_STA_STOP:
            log_event("EVENT=STA_STOP");
            break;
            
        case ARDUINO_EVENT_WIFI_STA_CONNECTED: {
            log_event("EVENT=STA_CONNECTED");
            test_state.channel = WiFi.channel();
            const uint8_t* bssid = WiFi.BSSID();
            if (bssid) {
                memcpy(test_state.bssid, bssid, 6);
            }
            break;
        }
        
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: {
            log_event("EVENT=STA_DISCONNECTED");
            test_state.connected = false;
            break;
        }
        
        case ARDUINO_EVENT_WIFI_STA_GOT_IP: {
            char msg[256];
            snprintf(msg, sizeof(msg), "EVENT=GOT_IP ip=%s gateway=%s mask=%s",
                WiFi.localIP().toString().c_str(),
                WiFi.gatewayIP().toString().c_str(),
                WiFi.subnetMask().toString().c_str());
            log_event(msg);
            test_state.connected = true;
            break;
        }
        
        case ARDUINO_EVENT_WIFI_STA_LOST_IP:
            log_event("EVENT=LOST_IP");
            test_state.connected = false;
            break;
            
        default: {
            char msg[64];
            snprintf(msg, sizeof(msg), "EVENT=UNKNOWN code=%d", event);
            log_event(msg);
            break;
        }
    }
}
```

**Action**: Add this function to `OpenRemote/src/main.cpp`.

**Verification**: 
- Code compiles
- Event handler is registered in `setup()`

---

## Step 8: Complete setup() Function

### 8.1 Implement Full setup()

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace the `setup()` function with this complete version:

```cpp
void setup() {
    // Initialize serial
    Serial.begin(115200);
    delay(1000);
    
    // Initialize test state
    test_state.boot_time = millis();
    test_state.attempt_count = 0;
    test_state.connected = false;
    test_state.bssid_captured = false;
    test_state.rssi = 0;
    test_state.channel = 0;
    memset(test_state.bssid, 0, 6);
    
    Serial.println("\n=== OpenRemote Phase 1: WiFi Test Firmware ===");
    Serial.println("Project: OpenRemote");
    Serial.println("Location: C:\\Users\\ian\\projects\\OpenRemote");
    Serial.println("Starting WiFi connection test...\n");
    
    // Register WiFi event handler
    WiFi.onEvent(WiFiEvent);
    
    // Configure WiFi
    configureWiFi();
    
    // Scan for networks
    bool target_found = scanNetworks();
    
    if (!target_found) {
        log_event("ERROR", "Target network not found in scan");
        Serial.println("\n*** ERROR: Target network not found! ***");
        Serial.println("Please check:");
        Serial.println("  1. SSID name is correct");
        Serial.println("  2. Network is 2.4 GHz (not 5 GHz)");
        Serial.println("  3. Network is in range");
        Serial.println("  4. Network SSID is visible (not hidden)\n");
        return;
    }
    
    // Attempt connection
    bool success = attemptConnection();
    
    if (success) {
        Serial.println("*** WiFi connection successful! ***\n");
    } else {
        Serial.println("*** WiFi connection failed! ***\n");
        Serial.println("Will retry in loop()...\n");
    }
}
```

**Action**: Replace the `setup()` function in `OpenRemote/src/main.cpp`.

**Verification**: 
- Code compiles
- All functions are called in correct order

---

## Step 9: Implement loop() Function

### 9.1 Add Status Monitoring

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace the `loop()` function with this version:

```cpp
void loop() {
    static unsigned long last_status_check = 0;
    unsigned long current_time = millis();
    
    // Check connection status periodically
    if (current_time - last_status_check >= STATUS_CHECK_INTERVAL_MS) {
        last_status_check = current_time;
        
        if (test_state.connected) {
            wl_status_t status = WiFi.status();
            if (status == WL_CONNECTED) {
                int8_t current_rssi = WiFi.RSSI();
                if (current_rssi != test_state.rssi) {
                    test_state.rssi = current_rssi;
                }
                
                unsigned long uptime = (current_time - test_state.boot_time) / 1000;
                char status_msg[256];
                snprintf(status_msg, sizeof(status_msg),
                    "STATUS connected uptime=%lus rssi=%d ip=%s",
                    uptime, current_rssi, WiFi.localIP().toString().c_str());
                log_event(status_msg);
            } else {
                log_event("STATUS", "disconnected");
                test_state.connected = false;
                
                // Attempt reconnection
                Serial.println("\n*** Connection lost, attempting reconnect... ***\n");
                delay(2000);
                bool success = attemptConnection();
                if (success) {
                    Serial.println("*** Reconnection successful! ***\n");
                } else {
                    Serial.println("*** Reconnection failed, will retry later ***\n");
                }
            }
        } else {
            // Not connected - attempt connection
            unsigned long elapsed = current_time - test_state.boot_time;
            if (elapsed > 5000) {  // Wait 5 seconds before retry
                Serial.println("\n*** Attempting connection... ***\n");
                bool success = attemptConnection();
                if (success) {
                    Serial.println("*** Connection successful! ***\n");
                }
            }
        }
    }
    
    delay(100);  // Small delay to prevent watchdog issues
}
```

**Action**: Replace the `loop()` function in `OpenRemote/src/main.cpp`.

**Verification**: 
- Code compiles
- Loop monitors connection status

---

## Step 10: Final Code Review

### 10.1 Complete File Structure

**File**: `OpenRemote/src/main.cpp`

**Action**: Verify `OpenRemote/src/main.cpp` contains all these components in order:

1. File header comment (project name, purpose, location)
2. Includes (`#include <Arduino.h>`, `#include <WiFi.h>`)
3. Configuration constants (`#define SSID_NAME`, etc.)
4. `WiFiTestState` struct
5. Logging functions (`log_event`, `log_event_fmt`)
6. `WiFiEvent` handler
7. `configureWiFi()` function
8. `scanNetworks()` function
9. `attemptConnection()` function
10. `setup()` function
11. `loop()` function

**Action**: Review the complete file and ensure all functions are present.

**Verification**: 
- File compiles without errors: `pio run -e esp32-s3-devkitc-1`
- No warnings (or only acceptable warnings)

---

## Step 11: Build and Upload

### 11.1 Kill Existing Processes

**Action**: Run these commands to ensure no processes are holding the COM port:

```powershell
cd C:\Users\ian\projects\OpenRemote
taskkill /F /IM python.exe 2>$null
taskkill /F /IM platformio.exe 2>$null
Start-Sleep -Seconds 3
```

### 11.2 Build Firmware

**Action**: Build the firmware from the OpenRemote directory:

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Expected Output**:
- `[SUCCESS]` message
- No compilation errors
- Binary size information

**Verification**: 
- Build succeeds
- No errors or critical warnings

### 11.3 Upload Firmware

**Action**: Upload to ESP32:

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1 -t upload
```

**Expected Output**:
- `Writing at 0x...` progress
- `[SUCCESS]` message
- `Hard resetting via RTS pin...`

**Verification**: 
- Upload succeeds
- ESP32 resets after upload

---

## Step 12: Monitor Serial Output

### 12.1 Start Serial Monitor

**Action**: Start the serial monitor:

```powershell
cd C:\Users\ian\projects\OpenRemote
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

**Expected Output** (successful connection):

```
=== OpenRemote Phase 1: WiFi Test Firmware ===
Project: OpenRemote
Location: C:\Users\ian\projects\OpenRemote
Starting WiFi connection test...

[WiFi][0000123] INIT_START Configuring WiFi...
[WiFi][0000150] CONFIG mode=STA sleep=OFF autoReconnect=OFF autoConnect=OFF hostname=OpenRemote-WiFi-Test
[WiFi][0000200] INIT_COMPLETE WiFi configured
[WiFi][0000200] SCAN_START Scanning for networks...
[WiFi][0003456] SCAN_DONE networks=3 duration=3256ms
[WiFi][0003500] SCAN_RESULT ssid=OpenPlotter rssi=-45 channel=6 auth=WPA2-PSK bssid=AA:BB:CC:DD:EE:FF
[WiFi][0003500] SCAN_RESULT target_found
[WiFi][0003500] TARGET_INFO ssid=OpenPlotter rssi=-45 channel=6 bssid=AA:BB:CC:DD:EE:FF
[WiFi][0004000] CONNECT_START ssid=OpenPlotter attempt=1
[WiFi][0004000] CONNECT_METHOD bssid_locked channel=6 bssid=AA:BB:CC:DD:EE:FF
[WiFi][0004100] EVENT=STA_START
[WiFi][0005230] EVENT=STA_CONNECTED
[WiFi][0006100] EVENT=GOT_IP ip=10.42.0.240 gateway=10.42.0.1 mask=255.255.255.0
[WiFi][0006150] CONNECT_SUCCESS duration=2150ms attempts=1 rssi=-45 ip=10.42.0.240 gateway=10.42.0.1 subnet=255.255.255.0

=== WiFi CONNECTION SUCCESSFUL ===
Connected to: OpenPlotter
IP Address: 10.42.0.240
Gateway: 10.42.0.1
Subnet Mask: 255.255.255.0
DNS Server: 10.42.0.1
Signal Strength: -45 dBm
Channel: 6
MAC Address: XX:XX:XX:XX:XX:XX
===================================

*** WiFi connection successful! ***

[WiFi][0010000] STATUS connected uptime=10s rssi=-45 ip=10.42.0.240
[WiFi][0020000] STATUS connected uptime=20s rssi=-45 ip=10.42.0.240
...
```

**Action**: Monitor serial output for 5+ minutes.

**Verification**: 
- Connection succeeds within 15 seconds
- Status updates every 10 seconds
- No disconnections during 5-minute test
- RSSI is > -70 dBm

---

## Step 13: Testing and Verification

### 13.1 Test Checklist

**Action**: Perform these tests and check off each item:

- [ ] **Cold Boot Test**: Power cycle ESP32, verify connection within 15 seconds
- [ ] **Stability Test**: Run for 5+ minutes, verify no disconnections
- [ ] **RSSI Check**: Verify RSSI > -70 dBm (acceptable signal strength)
- [ ] **IP Address**: Verify IP address obtained via DHCP
- [ ] **Ping Test**: From host PC, ping ESP32 IP address (should respond)
- [ ] **Log Format**: Verify structured log format is consistent
- [ ] **Reconnection Test**: Manually disconnect WiFi (if possible), verify reconnection

### 13.2 Expected Test Results

| Test | Expected Result | Pass/Fail |
|------|----------------|-----------|
| Cold Boot Connection | Connects within 15 seconds | [ ] |
| 5-Minute Stability | No disconnections | [ ] |
| RSSI | > -70 dBm | [ ] |
| IP Address | Valid DHCP address | [ ] |
| Ping Response | Responds to ping | [ ] |
| Log Format | Structured, consistent | [ ] |
| Reconnection | Reconnects automatically | [ ] |

### 13.3 Troubleshooting

**If connection fails:**

1. **Check SSID and Password**:
   - Verify `SSID_NAME` matches exactly (case-sensitive)
   - Verify `SSID_PASSWORD` is correct

2. **Check Network Requirements**:
   - Network must be 2.4 GHz (not 5 GHz)
   - Network must use WPA2-PSK (recommended)
   - Network SSID must be visible (not hidden)

3. **Check Signal Strength**:
   - Move ESP32 closer to access point
   - Check RSSI in scan results (should be > -70 dBm)

4. **Check Serial Output**:
   - Look for error messages
   - Check WiFi status codes
   - Verify scan finds target network

**Common Issues:**

| Issue | Solution |
|-------|----------|
| "NO_SSID_AVAIL" | Check SSID name, ensure 2.4 GHz network |
| "CONNECT_FAILED" | Check password, verify WPA2-PSK security |
| Timeout | Increase `WIFI_CONNECT_TIMEOUT_MS` or check signal strength |
| No scan results | Check network is 2.4 GHz, move closer to AP |

---

## Step 14: Documentation and Approval

### 14.1 Document Results

**Action**: Create a test results document:

**File**: `OpenRemote/docs/phase1_test_results.md`

**Content**:
- Test date and time
- ESP32 MAC address
- Target SSID
- Connection times (average, min, max)
- RSSI values
- Success rate
- Any issues encountered
- Screenshots of serial output (optional)

### 14.2 Code Review

**Action**: Review the complete `OpenRemote/src/main.cpp` file:

- [ ] Code is clean and well-commented
- [ ] All functions are implemented
- [ ] Logging is comprehensive
- [ ] Error handling is present
- [ ] Code follows best practices from test results

### 14.3 Approval Checklist

Before proceeding to Phase 2, verify:

- [ ] WiFi connects reliably (>95% success rate)
- [ ] Connection time is acceptable (<3 seconds average)
- [ ] Stability test passes (5+ minutes)
- [ ] Code compiles without errors
- [ ] Serial output is clear and structured
- [ ] All test criteria from Step 13.1 are met
- [ ] Test results are documented

**Approval Required**: User confirms all items checked before proceeding to Phase 2

---

## Step 15: Prepare for Phase 2

### 15.1 Backup Phase 1 Code

**Action**: Create a backup of the working Phase 1 code:

```powershell
cd C:\Users\ian\projects\OpenRemote
Copy-Item src\main.cpp src\main.cpp.phase1_working
```

### 15.2 Document Phase 1 Completion

**Action**: Update this plan file with:
- Completion date
- Test results summary
- Any lessons learned
- Notes for Phase 2

---

## Success Criteria Summary

Phase 1 is complete when:

1. WiFi connects within 15 seconds on cold boot
2. Connection persists for 5+ minutes without drops
3. Serial output shows structured connection logs
4. RSSI > -70 dBm when connected
5. IP address obtained via DHCP
6. Code compiles and runs without errors
7. All tests pass (Step 13.1)
8. Test results documented
9. Code reviewed and approved

---

## Next Steps

Once Phase 1 is complete and approved:

- **Phase 2**: WiFi Stability & Reconnection Tests
  - Add reconnection logic
  - Add connection metrics
  - Test reconnection scenarios
  - Improve error handling

---

## Project File Summary

**All files created in OpenRemote workspace:**

| File | Purpose |
|------|---------|
| `OpenRemote/platformio.ini` | PlatformIO build configuration |
| `OpenRemote/src/main.cpp` | Phase 1 WiFi test firmware |
| `OpenRemote/include/README` | Placeholder for headers |
| `OpenRemote/lib/README` | Placeholder for libraries |
| `OpenRemote/test/README` | Placeholder for tests |
| `OpenRemote/docs/plans/phase1_wifi_test.md` | This plan file |
| `OpenRemote/docs/phase1_test_results.md` | Test results (created in Step 14) |

**Reference files (in original project, not modified):**

| File | Purpose |
|------|---------|
| `5.79-inch-E-ink-dashboard-with-LVGL-9/test/wifi_test.cpp` | WiFi test patterns reference |
| `5.79-inch-E-ink-dashboard-with-LVGL-9/docs/wifi_test_results.md` | Proven configuration reference |
| `5.79-inch-E-ink-dashboard-with-LVGL-9/platformio.ini` | Build config reference |

---

## Notes

- Keep serial monitor open during testing to catch any issues
- Document any deviations from expected behavior
- Save serial output logs for reference
- Test in the actual deployment environment if possible
- Consider testing at different distances from access point
- The original `5.79-inch-E-ink-dashboard-with-LVGL-9` project is preserved and unchanged

---

**End of Phase 1 Plan**
