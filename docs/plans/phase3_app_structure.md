# Phase 3: Application Structure & WiFi Module - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Refactor WiFi code into a reusable module and establish clean application architecture ready for display integration.

**Project Location**: `C:\Users\ian\projects\OpenRemote`

**Builds On**: Phase 2 (`src/main.cpp`) - WiFi stability with metrics and reconnection

**Success Criteria**:
- WiFi code extracted to separate module (`src/wifi/`)
- Configuration separated into header file (`include/config.h`)
- Clean `main.cpp` with modular architecture
- All Phase 2 functionality preserved
- Compiles and connects successfully
- Git commits at each milestone

**Estimated Time**: 1-2 hours

---

## Prerequisites

### Phase 2 Completion
- WiFi connects reliably (100% stress test pass)
- Reconnection logic working
- Metrics tracking working
- Code committed to git

### Git Repository
- Initialized at `C:\Users\ian\projects\OpenRemote`
- Phase 2 committed as initial commit

---

## Step 1: Create Configuration Header

### 1.1 Create Config File

**File**: `OpenRemote/include/config.h`

**Action**: Create configuration header with all settings:

```cpp
/*
 * OpenRemote Configuration
 * 
 * Central configuration file for all settings
 */

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// WiFi Configuration
// ============================================================================

#define WIFI_SSID "OpenPlotter"
#define WIFI_PASSWORD "12345678"
#define WIFI_HOSTNAME "OpenRemote"

// Connection timeouts (milliseconds)
#define WIFI_CONNECT_TIMEOUT_MS 15000
#define WIFI_RECONNECT_DELAY_MS 2000
#define WIFI_RECONNECT_MAX_DELAY_MS 30000
#define WIFI_RECONNECT_BACKOFF_MULTIPLIER 1.5f
#define WIFI_MAX_RECONNECT_ATTEMPTS 5

// Status check interval (milliseconds)
#define WIFI_STATUS_CHECK_INTERVAL_MS 10000

// ============================================================================
// SignalK Configuration (for future use)
// ============================================================================

#define SIGNALK_HOST "10.42.0.1"
#define SIGNALK_PORT 3000
#define SIGNALK_RECONNECT_DELAY_MS 2000
#define SIGNALK_RECONNECT_MAX_DELAY_MS 30000

// ============================================================================
// Display Configuration (for future use)
// ============================================================================

#define DISPLAY_WIDTH 792
#define DISPLAY_HEIGHT 272
#define DISPLAY_UPDATE_INTERVAL_MS 5000

// E-Paper pin assignments
#define EPD_CS_PIN 45
#define EPD_DC_PIN 46
#define EPD_RST_PIN 47
#define EPD_BUSY_PIN 48
#define EPD_POWER_PIN 7

// ============================================================================
// Debug Configuration
// ============================================================================

#define DEBUG_WIFI 1
#define DEBUG_SIGNALK 1
#define DEBUG_DISPLAY 1

// ============================================================================
// Feature Flags
// ============================================================================

#define ENABLE_WIFI_METRICS 1
#define ENABLE_WIFI_STRESS_TEST 0  // Set to 1 to enable stress test on boot
#define WIFI_STRESS_TEST_CYCLES 10

#endif // CONFIG_H
```

**Verification**: 
- File created at `include/config.h`
- No syntax errors

### 1.2 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add include/config.h
git commit -m "Add centralized configuration header"
```

---

## Step 2: Create WiFi Module Header

### 2.1 Create WiFi Header

**File**: `OpenRemote/include/wifi_manager.h`

**Action**: Create WiFi module header:

```cpp
/*
 * WiFi Manager Module
 * 
 * Handles WiFi connection, reconnection, and metrics tracking
 */

#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>

// ============================================================================
// WiFi Connection State
// ============================================================================

enum WiFiConnectionState {
    WIFI_STATE_DISCONNECTED,
    WIFI_STATE_CONNECTING,
    WIFI_STATE_CONNECTED,
    WIFI_STATE_RECONNECTING,
    WIFI_STATE_ERROR
};

// ============================================================================
// WiFi Metrics Structure
// ============================================================================

struct WiFiMetrics {
    // Counters
    int total_attempts;
    int successful_connections;
    int failed_connections;
    int disconnects;
    int reconnect_attempts;
    int reconnect_successes;
    
    // Timing (milliseconds)
    unsigned long total_connect_time;
    unsigned long min_connect_time;
    unsigned long max_connect_time;
    unsigned long last_connect_time;
    
    // Connection tracking
    unsigned long current_session_start;
    unsigned long longest_session;
    unsigned long total_connected_time;
    
    // RSSI tracking
    int8_t min_rssi;
    int8_t max_rssi;
    int32_t rssi_sum;
    int rssi_samples;
    
    // Methods
    void reset();
    float getSuccessRate();
    unsigned long getAverageConnectTime();
    int8_t getAverageRSSI();
    void recordSuccess(unsigned long connect_time, int8_t rssi);
    void recordFailure();
    void recordReconnectAttempt();
    void recordReconnectSuccess(unsigned long connect_time, int8_t rssi);
    void recordDisconnect();
    void recordRSSI(int8_t rssi);
};

// ============================================================================
// WiFi Manager Class
// ============================================================================

class WiFiManager {
public:
    WiFiManager();
    
    // Initialization
    void begin();
    void begin(const char* ssid, const char* password);
    
    // Connection management
    bool connect();
    void disconnect();
    void reconnect();
    
    // Main loop handler
    void loop();
    
    // Status
    bool isConnected();
    WiFiConnectionState getState();
    IPAddress getIP();
    int8_t getRSSI();
    uint8_t getChannel();
    String getMacAddress();
    
    // Metrics
    WiFiMetrics& getMetrics();
    void printMetrics();
    void resetMetrics();
    
    // Stress test
    void runStressTest(int cycles = 10);
    
    // Callbacks
    typedef void (*ConnectionCallback)(WiFiConnectionState state, const char* message);
    void setConnectionCallback(ConnectionCallback callback);

private:
    // Configuration
    const char* _ssid;
    const char* _password;
    const char* _hostname;
    
    // State
    WiFiConnectionState _state;
    unsigned long _boot_time;
    unsigned long _connect_start_time;
    int _attempt_count;
    
    // BSSID locking
    uint8_t _bssid[6];
    uint8_t _channel;
    bool _bssid_captured;
    
    // Reconnection state machine
    enum ReconnectState {
        RECONNECT_IDLE,
        RECONNECT_WAITING,
        RECONNECT_ATTEMPTING
    };
    ReconnectState _reconnect_state;
    int _reconnect_attempt_count;
    unsigned long _reconnect_next_time;
    unsigned long _reconnect_delay;
    
    // Metrics
    WiFiMetrics _metrics;
    
    // Callback
    ConnectionCallback _connection_callback;
    
    // Internal methods
    void configure();
    bool scanNetworks();
    bool attemptConnection(bool is_reconnect);
    void handleReconnection();
    void resetReconnectState();
    void logEvent(const char* event, const char* details = "");
    static void onWiFiEvent(WiFiEvent_t event);
};

// Global instance
extern WiFiManager wifiManager;

#endif // WIFI_MANAGER_H
```

**Verification**: 
- File created at `include/wifi_manager.h`
- No syntax errors

---

## Step 3: Create WiFi Module Implementation

### 3.1 Create WiFi Source File

**File**: `OpenRemote/src/wifi/wifi_manager.cpp`

**Action**: Implement WiFi manager (extract from main.cpp):

```cpp
/*
 * WiFi Manager Implementation
 * 
 * Extracted from Phase 2 main.cpp
 */

#include "wifi_manager.h"
#include "config.h"

// Global instance
WiFiManager wifiManager;

// Static reference for event handler
static WiFiManager* _instance = nullptr;

// ============================================================================
// WiFiMetrics Implementation
// ============================================================================

void WiFiMetrics::reset() {
    total_attempts = 0;
    successful_connections = 0;
    failed_connections = 0;
    disconnects = 0;
    reconnect_attempts = 0;
    reconnect_successes = 0;
    
    total_connect_time = 0;
    min_connect_time = UINT32_MAX;
    max_connect_time = 0;
    last_connect_time = 0;
    
    current_session_start = 0;
    longest_session = 0;
    total_connected_time = 0;
    
    min_rssi = 0;
    max_rssi = -128;
    rssi_sum = 0;
    rssi_samples = 0;
}

float WiFiMetrics::getSuccessRate() {
    if (total_attempts == 0) return 0.0f;
    return (float)successful_connections / (float)total_attempts * 100.0f;
}

unsigned long WiFiMetrics::getAverageConnectTime() {
    if (successful_connections == 0) return 0;
    return total_connect_time / successful_connections;
}

int8_t WiFiMetrics::getAverageRSSI() {
    if (rssi_samples == 0) return 0;
    return (int8_t)(rssi_sum / rssi_samples);
}

void WiFiMetrics::recordSuccess(unsigned long connect_time, int8_t rssi) {
    total_attempts++;
    successful_connections++;
    last_connect_time = connect_time;
    total_connect_time += connect_time;
    
    if (connect_time < min_connect_time) min_connect_time = connect_time;
    if (connect_time > max_connect_time) max_connect_time = connect_time;
    
    current_session_start = millis();
    recordRSSI(rssi);
}

void WiFiMetrics::recordFailure() {
    total_attempts++;
    failed_connections++;
}

void WiFiMetrics::recordReconnectAttempt() {
    reconnect_attempts++;
}

void WiFiMetrics::recordReconnectSuccess(unsigned long connect_time, int8_t rssi) {
    reconnect_successes++;
    recordSuccess(connect_time, rssi);
}

void WiFiMetrics::recordDisconnect() {
    disconnects++;
    if (current_session_start > 0) {
        unsigned long session_duration = millis() - current_session_start;
        total_connected_time += session_duration;
        if (session_duration > longest_session) {
            longest_session = session_duration;
        }
        current_session_start = 0;
    }
}

void WiFiMetrics::recordRSSI(int8_t rssi) {
    rssi_sum += rssi;
    rssi_samples++;
    if (rssi > max_rssi) max_rssi = rssi;
    if (rssi < min_rssi) min_rssi = rssi;
}

// ============================================================================
// WiFiManager Implementation
// ============================================================================

WiFiManager::WiFiManager() {
    _ssid = WIFI_SSID;
    _password = WIFI_PASSWORD;
    _hostname = WIFI_HOSTNAME;
    _state = WIFI_STATE_DISCONNECTED;
    _boot_time = 0;
    _connect_start_time = 0;
    _attempt_count = 0;
    _channel = 0;
    _bssid_captured = false;
    memset(_bssid, 0, 6);
    _reconnect_state = RECONNECT_IDLE;
    _reconnect_attempt_count = 0;
    _reconnect_next_time = 0;
    _reconnect_delay = WIFI_RECONNECT_DELAY_MS;
    _connection_callback = nullptr;
    _instance = this;
}

void WiFiManager::begin() {
    begin(_ssid, _password);
}

void WiFiManager::begin(const char* ssid, const char* password) {
    _ssid = ssid;
    _password = password;
    _boot_time = millis();
    _metrics.reset();
    resetReconnectState();
    
    // Register event handler
    WiFi.onEvent(onWiFiEvent);
    
    // Configure WiFi
    configure();
    
    // Scan for networks
    if (scanNetworks()) {
        // Connect
        connect();
    } else {
        logEvent("ERROR", "Target network not found");
        _state = WIFI_STATE_ERROR;
        if (_connection_callback) {
            _connection_callback(_state, "Target network not found");
        }
    }
}

void WiFiManager::configure() {
    logEvent("INIT_START", "Configuring WiFi...");
    
    WiFi.disconnect(true, true);
    delay(500);
    WiFi.mode(WIFI_OFF);
    delay(1000);
    
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    WiFi.setAutoReconnect(false);
    WiFi.setAutoConnect(false);
    WiFi.setHostname(_hostname);
    
    logEvent("INIT_COMPLETE", "WiFi configured");
}

bool WiFiManager::scanNetworks() {
    logEvent("SCAN_START", "Scanning for networks...");
    unsigned long scan_start = millis();
    
    int n = WiFi.scanNetworks();
    unsigned long scan_duration = millis() - scan_start;
    
    char msg[128];
    snprintf(msg, sizeof(msg), "SCAN_DONE networks=%d duration=%lums", n, scan_duration);
    logEvent(msg);
    
    if (n == 0) {
        return false;
    }
    
    // Find target network
    for (int i = 0; i < n; i++) {
        if (WiFi.SSID(i) == _ssid) {
            _channel = WiFi.channel(i);
            uint8_t* bssid = (uint8_t*)WiFi.BSSID(i);
            memcpy(_bssid, bssid, 6);
            _bssid_captured = true;
            
            char target_msg[256];
            snprintf(target_msg, sizeof(target_msg),
                "TARGET_FOUND ssid=%s rssi=%d channel=%d bssid=%02X:%02X:%02X:%02X:%02X:%02X",
                _ssid, WiFi.RSSI(i), _channel,
                _bssid[0], _bssid[1], _bssid[2], _bssid[3], _bssid[4], _bssid[5]);
            logEvent(target_msg);
            return true;
        }
    }
    
    return false;
}

bool WiFiManager::connect() {
    return attemptConnection(false);
}

bool WiFiManager::attemptConnection(bool is_reconnect) {
    _attempt_count++;
    _connect_start_time = millis();
    _state = is_reconnect ? WIFI_STATE_RECONNECTING : WIFI_STATE_CONNECTING;
    
    if (is_reconnect) {
        _metrics.recordReconnectAttempt();
    }
    
    char msg[128];
    snprintf(msg, sizeof(msg), "CONNECT_START ssid=%s attempt=%d reconnect=%s", 
        _ssid, _attempt_count, is_reconnect ? "true" : "false");
    logEvent(msg);
    
    if (_bssid_captured) {
        WiFi.begin(_ssid, _password, _channel, _bssid, true);
    } else {
        WiFi.begin(_ssid, _password);
    }
    
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < WIFI_CONNECT_TIMEOUT_MS) {
        delay(500);
    }
    
    unsigned long connect_duration = millis() - _connect_start_time;
    
    if (WiFi.status() == WL_CONNECTED) {
        int8_t rssi = WiFi.RSSI();
        _state = WIFI_STATE_CONNECTED;
        
        if (is_reconnect) {
            _metrics.recordReconnectSuccess(connect_duration, rssi);
        } else {
            _metrics.recordSuccess(connect_duration, rssi);
        }
        
        char conn_msg[256];
        snprintf(conn_msg, sizeof(conn_msg),
            "CONNECT_SUCCESS duration=%lums rssi=%d ip=%s",
            connect_duration, rssi, WiFi.localIP().toString().c_str());
        logEvent(conn_msg);
        
        if (_connection_callback) {
            _connection_callback(_state, "Connected");
        }
        
        return true;
    } else {
        _metrics.recordFailure();
        _state = WIFI_STATE_DISCONNECTED;
        logEvent("CONNECT_FAILED");
        
        if (_connection_callback) {
            _connection_callback(_state, "Connection timeout");
        }
        
        return false;
    }
}

void WiFiManager::disconnect() {
    WiFi.disconnect(true);
    _state = WIFI_STATE_DISCONNECTED;
    _metrics.recordDisconnect();
}

void WiFiManager::reconnect() {
    disconnect();
    delay(1000);
    connect();
}

void WiFiManager::loop() {
    static unsigned long last_status_check = 0;
    static unsigned long last_rssi_sample = 0;
    unsigned long now = millis();
    
    // Handle reconnection if needed
    if (_state != WIFI_STATE_CONNECTED || WiFi.status() != WL_CONNECTED) {
        handleReconnection();
    } else {
        if (_reconnect_state != RECONNECT_IDLE) {
            resetReconnectState();
        }
    }
    
    // Sample RSSI periodically
    if (_state == WIFI_STATE_CONNECTED && (now - last_rssi_sample >= 5000)) {
        last_rssi_sample = now;
        if (WiFi.status() == WL_CONNECTED) {
            _metrics.recordRSSI(WiFi.RSSI());
        }
    }
    
    // Status check
    if (now - last_status_check >= WIFI_STATUS_CHECK_INTERVAL_MS) {
        last_status_check = now;
        
        if (_state == WIFI_STATE_CONNECTED && WiFi.status() == WL_CONNECTED) {
            unsigned long uptime = (now - _boot_time) / 1000;
            unsigned long session = 0;
            if (_metrics.current_session_start > 0) {
                session = (now - _metrics.current_session_start) / 1000;
            }
            
            char status_msg[256];
            snprintf(status_msg, sizeof(status_msg),
                "STATUS connected uptime=%lus session=%lus rssi=%d ip=%s heap=%d",
                uptime, session, WiFi.RSSI(), 
                WiFi.localIP().toString().c_str(), ESP.getFreeHeap());
            logEvent(status_msg);
        }
    }
}

void WiFiManager::handleReconnection() {
    unsigned long now = millis();
    
    switch (_reconnect_state) {
        case RECONNECT_IDLE:
            if (_state != WIFI_STATE_CONNECTED && WiFi.status() != WL_CONNECTED) {
                logEvent("RECONNECT_INIT");
                _reconnect_state = RECONNECT_WAITING;
                _reconnect_attempt_count = 0;
                _reconnect_delay = WIFI_RECONNECT_DELAY_MS;
                _reconnect_next_time = now + _reconnect_delay;
            }
            break;
            
        case RECONNECT_WAITING:
            if (now >= _reconnect_next_time) {
                _reconnect_state = RECONNECT_ATTEMPTING;
            }
            break;
            
        case RECONNECT_ATTEMPTING:
            _reconnect_attempt_count++;
            
            if (attemptConnection(true)) {
                resetReconnectState();
            } else {
                if (_reconnect_attempt_count >= WIFI_MAX_RECONNECT_ATTEMPTS) {
                    // Rescan and retry
                    if (scanNetworks()) {
                        _reconnect_attempt_count = 0;
                        _reconnect_delay = WIFI_RECONNECT_DELAY_MS;
                    } else {
                        _reconnect_delay = WIFI_RECONNECT_MAX_DELAY_MS;
                    }
                } else {
                    _reconnect_delay = min(
                        (unsigned long)(_reconnect_delay * WIFI_RECONNECT_BACKOFF_MULTIPLIER),
                        (unsigned long)WIFI_RECONNECT_MAX_DELAY_MS
                    );
                }
                _reconnect_next_time = now + _reconnect_delay;
                _reconnect_state = RECONNECT_WAITING;
            }
            break;
    }
}

void WiFiManager::resetReconnectState() {
    _reconnect_state = RECONNECT_IDLE;
    _reconnect_attempt_count = 0;
    _reconnect_delay = WIFI_RECONNECT_DELAY_MS;
    _reconnect_next_time = 0;
}

bool WiFiManager::isConnected() {
    return _state == WIFI_STATE_CONNECTED && WiFi.status() == WL_CONNECTED;
}

WiFiConnectionState WiFiManager::getState() {
    return _state;
}

IPAddress WiFiManager::getIP() {
    return WiFi.localIP();
}

int8_t WiFiManager::getRSSI() {
    return WiFi.RSSI();
}

uint8_t WiFiManager::getChannel() {
    return WiFi.channel();
}

String WiFiManager::getMacAddress() {
    return WiFi.macAddress();
}

WiFiMetrics& WiFiManager::getMetrics() {
    return _metrics;
}

void WiFiManager::printMetrics() {
    Serial.println("\n========== CONNECTION METRICS ==========");
    Serial.printf("Total Attempts:       %d\n", _metrics.total_attempts);
    Serial.printf("Successful:           %d\n", _metrics.successful_connections);
    Serial.printf("Failed:               %d\n", _metrics.failed_connections);
    Serial.printf("Success Rate:         %.1f%%\n", _metrics.getSuccessRate());
    Serial.println("-----------------------------------------");
    Serial.printf("Avg Connect Time:     %lu ms\n", _metrics.getAverageConnectTime());
    Serial.printf("Min Connect Time:     %lu ms\n", _metrics.min_connect_time == UINT32_MAX ? 0 : _metrics.min_connect_time);
    Serial.printf("Max Connect Time:     %lu ms\n", _metrics.max_connect_time);
    Serial.println("-----------------------------------------");
    Serial.printf("Avg RSSI:             %d dBm\n", _metrics.getAverageRSSI());
    Serial.printf("Free Heap:            %d bytes\n", ESP.getFreeHeap());
    Serial.println("=========================================\n");
}

void WiFiManager::resetMetrics() {
    _metrics.reset();
}

void WiFiManager::setConnectionCallback(ConnectionCallback callback) {
    _connection_callback = callback;
}

void WiFiManager::logEvent(const char* event, const char* details) {
#if DEBUG_WIFI
    unsigned long elapsed = millis() - _boot_time;
    Serial.printf("[WiFi][%08lu] %s", elapsed, event);
    if (strlen(details) > 0) {
        Serial.printf(" %s", details);
    }
    Serial.println();
#endif
}

void WiFiManager::onWiFiEvent(WiFiEvent_t event) {
    if (!_instance) return;
    
    switch (event) {
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:
            _instance->logEvent("EVENT=STA_CONNECTED");
            break;
            
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
            _instance->logEvent("EVENT=STA_DISCONNECTED");
            if (_instance->_state == WIFI_STATE_CONNECTED) {
                _instance->_metrics.recordDisconnect();
                _instance->_state = WIFI_STATE_DISCONNECTED;
            }
            break;
            
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:
            _instance->logEvent("EVENT=GOT_IP");
            _instance->_state = WIFI_STATE_CONNECTED;
            break;
            
        default:
            break;
    }
}

void WiFiManager::runStressTest(int cycles) {
    Serial.println("\n############################################");
    Serial.printf("# WIFI STRESS TEST - %d CYCLES\n", cycles);
    Serial.println("############################################\n");
    
    _metrics.reset();
    
    for (int i = 1; i <= cycles; i++) {
        Serial.printf("\n--- CYCLE %d/%d ---\n", i, cycles);
        
        if (WiFi.status() == WL_CONNECTED) {
            disconnect();
            delay(1000);
        }
        
        delay(2000);  // Disconnect delay
        
        bool success = attemptConnection(false);
        
        if (success) {
            Serial.printf("Cycle %d: SUCCESS - %lu ms\n", i, _metrics.last_connect_time);
            delay(5000);  // Hold connection
            while (millis() % 500 < 100) {
                _metrics.recordRSSI(WiFi.RSSI());
                delay(500);
            }
        } else {
            Serial.printf("Cycle %d: FAILED\n", i);
        }
    }
    
    Serial.println("\n# STRESS TEST COMPLETE");
    printMetrics();
    
    float rate = _metrics.getSuccessRate();
    Serial.printf("\n%s - Success rate: %.1f%%\n", 
        rate >= 95.0f ? "PASSED" : "FAILED", rate);
}
```

**Verification**: 
- File created at `src/wifi/wifi_manager.cpp`
- Contains all WiFi logic from Phase 2

### 3.2 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add include/wifi_manager.h src/wifi/wifi_manager.cpp
git commit -m "Add WiFi manager module

Extracted WiFi functionality from main.cpp into reusable module:
- WiFiManager class with connection, reconnection, metrics
- WiFiMetrics struct for tracking connection stats
- Event-driven architecture with callbacks
- BSSID locking for fast reconnection
- Exponential backoff reconnection logic"
```

---

## Step 4: Refactor main.cpp

### 4.1 Create Clean main.cpp

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace with clean modular version:

```cpp
/*
 * OpenRemote - Marine Instrument Display
 * 
 * Phase 3: Application Structure
 * 
 * Main entry point with modular architecture.
 * WiFi is handled by WiFiManager module.
 */

#include <Arduino.h>
#include "config.h"
#include "wifi_manager.h"

// ============================================================================
// Application State
// ============================================================================

unsigned long boot_time = 0;

// ============================================================================
// WiFi Callbacks
// ============================================================================

void onWiFiStateChange(WiFiConnectionState state, const char* message) {
    switch (state) {
        case WIFI_STATE_CONNECTED:
            Serial.println("✓ WiFi Connected");
            Serial.printf("  IP: %s\n", wifiManager.getIP().toString().c_str());
            Serial.printf("  RSSI: %d dBm\n", wifiManager.getRSSI());
            break;
            
        case WIFI_STATE_DISCONNECTED:
            Serial.println("✗ WiFi Disconnected");
            break;
            
        case WIFI_STATE_RECONNECTING:
            Serial.println("⟳ WiFi Reconnecting...");
            break;
            
        case WIFI_STATE_ERROR:
            Serial.printf("⚠ WiFi Error: %s\n", message);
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
    Serial.println("  Phase 3: Application Structure");
    Serial.println("========================================\n");
    
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.println();
    
    // Initialize WiFi
    Serial.println("[INIT] Starting WiFi...");
    wifiManager.setConnectionCallback(onWiFiStateChange);
    wifiManager.begin();
    
#if ENABLE_WIFI_STRESS_TEST
    Serial.println("\n[TEST] Running WiFi stress test...");
    wifiManager.runStressTest(WIFI_STRESS_TEST_CYCLES);
#endif
    
    if (wifiManager.isConnected()) {
        Serial.println("\n[INIT] WiFi ready!");
    } else {
        Serial.println("\n[INIT] WiFi will reconnect in background");
    }
    
    // TODO: Phase 4 - Initialize display
    // TODO: Phase 5 - Initialize SignalK client
    
    Serial.println("\n[INIT] Setup complete, entering main loop\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    static unsigned long last_status = 0;
    unsigned long now = millis();
    
    // Handle WiFi
    wifiManager.loop();
    
    // Periodic status
    if (now - last_status >= 30000) {
        last_status = now;
        
        unsigned long uptime = (now - boot_time) / 1000;
        Serial.printf("[STATUS] Uptime: %lu s, Heap: %d, WiFi: %s\n",
            uptime,
            ESP.getFreeHeap(),
            wifiManager.isConnected() ? "Connected" : "Disconnected");
    }
    
    // TODO: Phase 4 - Handle display updates
    // TODO: Phase 5 - Handle SignalK data
    
    delay(10);
}
```

**Verification**: 
- Clean, modular main.cpp
- Uses WiFiManager module
- Placeholder comments for future phases

### 4.2 Update platformio.ini

**File**: `OpenRemote/platformio.ini`

**Action**: Update build configuration to include src subdirectories:

```ini
[env:esp32-s3-devkitc-1]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
board_build.arduino.memory_type = qio_opi
board_build.flash_mode = qio
board_build.psram_type = opi
board_upload.flash_size = 8MB
board_upload.maximum_size = 8388608
build_flags = 
	-I include
	-D CORE_DEBUG_LEVEL=1
build_src_filter = +<*> +<wifi/>
board_build.extra_flags = 
  	-DBOARD_HAS_PSRAM
monitor_speed = 115200

[platformio]
default_envs = esp32-s3-devkitc-1
```

### 4.3 Git Commit

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add -A
git commit -m "Refactor main.cpp to use WiFi manager module

- Clean main.cpp with modular architecture
- WiFi handled by WiFiManager class
- Callback-based state notifications
- Placeholder comments for future phases
- Updated platformio.ini for src subdirectories"
```

---

## Step 5: Build and Test

### 5.1 Build

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Expected**: Build succeeds with no errors

### 5.2 Upload and Test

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
  Phase 3: Application Structure
========================================

Free Heap: XXXXX bytes

[INIT] Starting WiFi...
[WiFi][00000XXX] INIT_START Configuring WiFi...
[WiFi][00000XXX] SCAN_DONE networks=XX duration=XXXXms
[WiFi][00000XXX] TARGET_FOUND ssid=OpenPlotter ...
[WiFi][00000XXX] CONNECT_START ssid=OpenPlotter attempt=1 reconnect=false
[WiFi][00000XXX] CONNECT_SUCCESS duration=XXXms rssi=-XX ip=10.42.0.240
✓ WiFi Connected
  IP: 10.42.0.240
  RSSI: -XX dBm

[INIT] WiFi ready!

[INIT] Setup complete, entering main loop

[WiFi][00010000] STATUS connected uptime=10s session=Xs rssi=-XX ip=10.42.0.240 heap=XXXXX
[STATUS] Uptime: 30 s, Heap: XXXXX, WiFi: Connected
```

### 5.3 Git Commit (if successful)

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git add -A
git commit -m "Phase 3 verified: WiFi module working

Build and test successful:
- WiFi connects via WiFiManager
- Callbacks working
- Status reporting working
- Ready for Phase 4 (Display)"
```

---

## Step 6: Create Git Tag

### 6.1 Tag Phase 3 Completion

**Action**:
```powershell
cd C:\Users\ian\projects\OpenRemote
git tag -a v0.3.0 -m "Phase 3 Complete: Application structure with WiFi module"
```

---

## Success Criteria Checklist

- [ ] `include/config.h` created with all settings
- [ ] `include/wifi_manager.h` created with WiFiManager class
- [ ] `src/wifi/wifi_manager.cpp` implemented
- [ ] `src/main.cpp` refactored to use module
- [ ] Build succeeds with no errors
- [ ] WiFi connects successfully
- [ ] Reconnection still works
- [ ] Status reporting works
- [ ] Git commits at each step
- [ ] Git tag v0.3.0 created

---

## Files Modified/Created

| File | Purpose |
|------|---------|
| `include/config.h` | Centralized configuration |
| `include/wifi_manager.h` | WiFi module header |
| `src/wifi/wifi_manager.cpp` | WiFi module implementation |
| `src/main.cpp` | Clean main entry point |
| `platformio.ini` | Updated build config |
| `docs/plans/phase3_app_structure.md` | This plan |

---

## Next Steps (Phase 4)

After Phase 3 is complete:

- **Phase 4**: Display Integration
  - Add LVGL library
  - Add GxEPD2 e-paper driver
  - Initialize display
  - Create basic UI
  - Test display refresh

---

## Git Workflow

Use git for all backups going forward:

```powershell
# View history
git log --oneline

# Create checkpoint
git add -A
git commit -m "Description of changes"

# Tag milestones
git tag -a vX.Y.Z -m "Phase X complete"

# View tags
git tag -l

# Restore to previous state
git checkout <commit-hash>

# Create branch for experiments
git checkout -b experiment-branch
```

---

**End of Phase 3 Plan**
