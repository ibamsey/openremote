# Phase 2: WiFi Stability & Reconnection Tests - Detailed Implementation Plan

> **Note:** This is a historical development plan document. The features described here have been implemented. TODO comments in this document are from the development history and do not represent current work items.

## Overview

**Goal**: Enhance the WiFi firmware with comprehensive connection metrics, robust reconnection logic, and stress testing capabilities to ensure reliable WiFi connectivity before adding display components.

**Project Location**: `C:\Users\ian\projects\OpenRemote`

**Builds On**: Phase 1 (`OpenRemote/src/main.cpp`) - Basic WiFi connection test

**Success Criteria**:
- Reconnects automatically after simulated disconnect
- Connection metrics tracked (success rate, average time, min/max times)
- Stress test: 10+ connect/disconnect cycles with >95% success rate
- No crashes during reconnection attempts
- Handles all WiFi status changes gracefully
- Heap memory stable (no leaks) during extended operation

**Estimated Time**: 2-3 hours

---

## Prerequisites

### Phase 1 Completion
- WiFi connects successfully (verified)
- Basic logging working (verified)
- `OpenRemote/src/main.cpp` contains Phase 1 code

### Hardware
- ESP32-S3-DevKitC-1 connected via USB
- Access to target WiFi network (OpenPlotter)
- USB cable for serial communication

### Software
- PlatformIO installed
- Serial monitor access (115200 baud)

---

## Step 1: Backup Phase 1 Code

### 1.1 Create Backup

**Action**: Create a backup of the working Phase 1 code before modifications:

```powershell
cd C:\Users\ian\projects\OpenRemote
Copy-Item src\main.cpp src\main.cpp.phase1_backup
```

**Verification**: 
- Backup file exists at `src/main.cpp.phase1_backup`

---

## Step 2: Add Connection Metrics Structure

### 2.1 Define Metrics Structure

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this structure after the configuration constants (around line 25):

```cpp
// ============================================================================
// Connection Metrics Tracking
// ============================================================================

struct ConnectionMetrics {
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
    
    // Connection uptime tracking
    unsigned long current_session_start;
    unsigned long longest_session;
    unsigned long total_connected_time;
    
    // RSSI tracking
    int8_t min_rssi;
    int8_t max_rssi;
    int32_t rssi_sum;
    int rssi_samples;
    
    // Initialize with defaults
    void reset() {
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
    
    // Calculate success rate
    float getSuccessRate() {
        if (total_attempts == 0) return 0.0f;
        return (float)successful_connections / (float)total_attempts * 100.0f;
    }
    
    // Calculate average connect time
    unsigned long getAverageConnectTime() {
        if (successful_connections == 0) return 0;
        return total_connect_time / successful_connections;
    }
    
    // Calculate average RSSI
    int8_t getAverageRSSI() {
        if (rssi_samples == 0) return 0;
        return (int8_t)(rssi_sum / rssi_samples);
    }
    
    // Record successful connection
    void recordSuccess(unsigned long connect_time, int8_t rssi) {
        total_attempts++;
        successful_connections++;
        last_connect_time = connect_time;
        total_connect_time += connect_time;
        
        if (connect_time < min_connect_time) min_connect_time = connect_time;
        if (connect_time > max_connect_time) max_connect_time = connect_time;
        
        current_session_start = millis();
        recordRSSI(rssi);
    }
    
    // Record failed connection
    void recordFailure() {
        total_attempts++;
        failed_connections++;
    }
    
    // Record reconnection attempt
    void recordReconnectAttempt() {
        reconnect_attempts++;
    }
    
    // Record successful reconnection
    void recordReconnectSuccess(unsigned long connect_time, int8_t rssi) {
        reconnect_successes++;
        recordSuccess(connect_time, rssi);
    }
    
    // Record disconnect
    void recordDisconnect() {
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
    
    // Record RSSI sample
    void recordRSSI(int8_t rssi) {
        rssi_sum += rssi;
        rssi_samples++;
        if (rssi > max_rssi) max_rssi = rssi;
        if (rssi < min_rssi) min_rssi = rssi;
    }
    
} metrics;
```

**Verification**: 
- Code compiles without errors
- `metrics` global variable is accessible

---

## Step 3: Add Stress Test Configuration

### 3.1 Add Test Mode Constants

**File**: `OpenRemote/src/main.cpp`

**Action**: Add these constants after the existing configuration constants:

```cpp
// ============================================================================
// Stress Test Configuration
// ============================================================================

#define STRESS_TEST_MODE false           // Set to true to enable stress testing
#define STRESS_TEST_CYCLES 10            // Number of connect/disconnect cycles
#define STRESS_TEST_CONNECTED_DURATION 5000   // How long to stay connected (ms)
#define STRESS_TEST_DISCONNECT_DELAY 2000     // Delay between cycles (ms)

// Reconnection configuration
#define MAX_RECONNECT_ATTEMPTS 5         // Max attempts before giving up
#define RECONNECT_DELAY_MS 2000          // Delay between reconnect attempts
#define RECONNECT_BACKOFF_MULTIPLIER 1.5 // Exponential backoff multiplier
#define RECONNECT_MAX_DELAY_MS 30000     // Maximum delay between attempts
```

**Verification**: 
- Constants are defined
- No syntax errors

---

## Step 4: Add Metrics Logging Function

### 4.1 Implement Metrics Print Function

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function after the logging helper functions:

```cpp
// ============================================================================
// Metrics Reporting Functions
// ============================================================================

void printMetrics() {
    Serial.println("\n========== CONNECTION METRICS ==========");
    Serial.printf("Total Attempts:       %d\n", metrics.total_attempts);
    Serial.printf("Successful:           %d\n", metrics.successful_connections);
    Serial.printf("Failed:               %d\n", metrics.failed_connections);
    Serial.printf("Success Rate:         %.1f%%\n", metrics.getSuccessRate());
    Serial.println("-----------------------------------------");
    Serial.printf("Disconnects:          %d\n", metrics.disconnects);
    Serial.printf("Reconnect Attempts:   %d\n", metrics.reconnect_attempts);
    Serial.printf("Reconnect Successes:  %d\n", metrics.reconnect_successes);
    Serial.println("-----------------------------------------");
    Serial.printf("Avg Connect Time:     %lu ms\n", metrics.getAverageConnectTime());
    Serial.printf("Min Connect Time:     %lu ms\n", metrics.min_connect_time == UINT32_MAX ? 0 : metrics.min_connect_time);
    Serial.printf("Max Connect Time:     %lu ms\n", metrics.max_connect_time);
    Serial.printf("Last Connect Time:    %lu ms\n", metrics.last_connect_time);
    Serial.println("-----------------------------------------");
    Serial.printf("Total Connected Time: %lu s\n", metrics.total_connected_time / 1000);
    Serial.printf("Longest Session:      %lu s\n", metrics.longest_session / 1000);
    Serial.println("-----------------------------------------");
    Serial.printf("Avg RSSI:             %d dBm\n", metrics.getAverageRSSI());
    Serial.printf("Min RSSI:             %d dBm\n", metrics.min_rssi);
    Serial.printf("Max RSSI:             %d dBm\n", metrics.max_rssi);
    Serial.printf("RSSI Samples:         %d\n", metrics.rssi_samples);
    Serial.println("-----------------------------------------");
    Serial.printf("Free Heap:            %d bytes\n", ESP.getFreeHeap());
    Serial.printf("Min Free Heap:        %d bytes\n", ESP.getMinFreeHeap());
    Serial.println("=========================================\n");
}

void logMetricsSummary() {
    char msg[256];
    snprintf(msg, sizeof(msg), 
        "METRICS attempts=%d success=%d fail=%d rate=%.1f%% avg_time=%lums heap=%d",
        metrics.total_attempts,
        metrics.successful_connections,
        metrics.failed_connections,
        metrics.getSuccessRate(),
        metrics.getAverageConnectTime(),
        ESP.getFreeHeap());
    log_event(msg);
}
```

**Verification**: 
- Functions compile without errors
- Can be called from anywhere in the code

---

## Step 5: Update WiFi Event Handler

### 5.1 Enhance Event Handler with Metrics

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace the `WiFiEvent` function with this enhanced version:

```cpp
// ============================================================================
// WiFi Event Handler (Enhanced with Metrics)
// ============================================================================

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
            if (test_state.connected) {
                // Was connected, now disconnected - record it
                metrics.recordDisconnect();
                test_state.connected = false;
            }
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
            if (test_state.connected) {
                metrics.recordDisconnect();
                test_state.connected = false;
            }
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

**Verification**: 
- Event handler compiles
- Disconnect events now record metrics

---

## Step 6: Update Connection Function with Metrics

### 6.1 Modify attemptConnection()

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace the `attemptConnection` function with this version that records metrics:

```cpp
// ============================================================================
// Connection Attempt Function (Enhanced with Metrics)
// ============================================================================

bool attemptConnection(bool is_reconnect = false) {
    test_state.attempt_count++;
    test_state.connect_start_time = millis();
    
    if (is_reconnect) {
        metrics.recordReconnectAttempt();
    }
    
    char msg[128];
    snprintf(msg, sizeof(msg), "CONNECT_START ssid=%s attempt=%d reconnect=%s", 
        SSID_NAME, test_state.attempt_count, is_reconnect ? "true" : "false");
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
    
    unsigned long connect_duration = millis() - test_state.connect_start_time;
    
    if (WiFi.status() == WL_CONNECTED) {
        test_state.rssi = WiFi.RSSI();
        test_state.connected = true;
        
        // Record metrics
        if (is_reconnect) {
            metrics.recordReconnectSuccess(connect_duration, test_state.rssi);
        } else {
            metrics.recordSuccess(connect_duration, test_state.rssi);
        }
        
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
        Serial.printf("Connect Duration: %lu ms\n", connect_duration);
        Serial.printf("Reconnect: %s\n", is_reconnect ? "Yes" : "No");
        Serial.println("===================================\n");
        
        return true;
    } else {
        // Record failure
        metrics.recordFailure();
        
        char fail_msg[128];
        snprintf(fail_msg, sizeof(fail_msg),
            "CONNECT_FAILED duration=%lums timeout=%dms",
            connect_duration, WIFI_CONNECT_TIMEOUT_MS);
        log_event(fail_msg);
        test_state.last_error = "Connection timeout";
        return false;
    }
}
```

**Verification**: 
- Function compiles
- Metrics are recorded on success/failure

---

## Step 7: Add Reconnection State Machine

### 7.1 Implement Reconnection Logic

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function after `attemptConnection()`:

```cpp
// ============================================================================
// Reconnection State Machine
// ============================================================================

enum ReconnectState {
    RECONNECT_IDLE,
    RECONNECT_WAITING,
    RECONNECT_ATTEMPTING,
    RECONNECT_SUCCESS,
    RECONNECT_FAILED
};

ReconnectState reconnect_state = RECONNECT_IDLE;
int reconnect_attempt_count = 0;
unsigned long reconnect_next_attempt_time = 0;
unsigned long reconnect_current_delay = RECONNECT_DELAY_MS;

void resetReconnectState() {
    reconnect_state = RECONNECT_IDLE;
    reconnect_attempt_count = 0;
    reconnect_current_delay = RECONNECT_DELAY_MS;
    reconnect_next_attempt_time = 0;
}

void handleReconnection() {
    unsigned long now = millis();
    
    switch (reconnect_state) {
        case RECONNECT_IDLE:
            // Check if we need to reconnect
            if (!test_state.connected && WiFi.status() != WL_CONNECTED) {
                log_event("RECONNECT_INIT", "Starting reconnection sequence");
                reconnect_state = RECONNECT_WAITING;
                reconnect_attempt_count = 0;
                reconnect_current_delay = RECONNECT_DELAY_MS;
                reconnect_next_attempt_time = now + reconnect_current_delay;
            }
            break;
            
        case RECONNECT_WAITING:
            // Wait before attempting reconnection
            if (now >= reconnect_next_attempt_time) {
                reconnect_state = RECONNECT_ATTEMPTING;
            }
            break;
            
        case RECONNECT_ATTEMPTING:
            reconnect_attempt_count++;
            
            char attempt_msg[128];
            snprintf(attempt_msg, sizeof(attempt_msg), 
                "RECONNECT_ATTEMPT attempt=%d/%d delay=%lums",
                reconnect_attempt_count, MAX_RECONNECT_ATTEMPTS, reconnect_current_delay);
            log_event(attempt_msg);
            
            // Try to reconnect
            if (attemptConnection(true)) {
                reconnect_state = RECONNECT_SUCCESS;
                log_event("RECONNECT_SUCCESS", "Reconnection successful");
                resetReconnectState();
            } else {
                if (reconnect_attempt_count >= MAX_RECONNECT_ATTEMPTS) {
                    reconnect_state = RECONNECT_FAILED;
                    log_event("RECONNECT_EXHAUSTED", "Max reconnection attempts reached");
                    
                    // Rescan networks and try again
                    Serial.println("\n*** Rescanning networks... ***\n");
                    if (scanNetworks()) {
                        // Found target, reset and try again
                        reconnect_attempt_count = 0;
                        reconnect_current_delay = RECONNECT_DELAY_MS;
                        reconnect_state = RECONNECT_WAITING;
                        reconnect_next_attempt_time = now + reconnect_current_delay;
                    } else {
                        // Target not found, wait longer before next scan
                        reconnect_next_attempt_time = now + RECONNECT_MAX_DELAY_MS;
                        reconnect_state = RECONNECT_WAITING;
                    }
                } else {
                    // Exponential backoff
                    reconnect_current_delay = min(
                        (unsigned long)(reconnect_current_delay * RECONNECT_BACKOFF_MULTIPLIER),
                        (unsigned long)RECONNECT_MAX_DELAY_MS
                    );
                    reconnect_next_attempt_time = now + reconnect_current_delay;
                    reconnect_state = RECONNECT_WAITING;
                    
                    char backoff_msg[128];
                    snprintf(backoff_msg, sizeof(backoff_msg), 
                        "RECONNECT_BACKOFF next_attempt_in=%lums", reconnect_current_delay);
                    log_event(backoff_msg);
                }
            }
            break;
            
        case RECONNECT_SUCCESS:
            // Already handled above
            resetReconnectState();
            break;
            
        case RECONNECT_FAILED:
            // Will be reset when scan succeeds or timeout
            break;
    }
}
```

**Verification**: 
- State machine compiles
- Handles all reconnection states

---

## Step 8: Add Stress Test Function

### 8.1 Implement Stress Test

**File**: `OpenRemote/src/main.cpp`

**Action**: Add this function after the reconnection state machine:

```cpp
// ============================================================================
// Stress Test Function
// ============================================================================

void runStressTest() {
    Serial.println("\n############################################");
    Serial.println("# WIFI STRESS TEST STARTING");
    Serial.printf("# Cycles: %d\n", STRESS_TEST_CYCLES);
    Serial.printf("# Connected Duration: %d ms\n", STRESS_TEST_CONNECTED_DURATION);
    Serial.printf("# Disconnect Delay: %d ms\n", STRESS_TEST_DISCONNECT_DELAY);
    Serial.println("############################################\n");
    
    // Reset metrics for clean test
    metrics.reset();
    
    for (int cycle = 1; cycle <= STRESS_TEST_CYCLES; cycle++) {
        Serial.printf("\n--- STRESS TEST CYCLE %d/%d ---\n", cycle, STRESS_TEST_CYCLES);
        
        // Ensure disconnected
        if (WiFi.status() == WL_CONNECTED || test_state.connected) {
            log_event("STRESS_DISCONNECT", "Disconnecting for test cycle");
            WiFi.disconnect(true);
            test_state.connected = false;
            delay(1000);
        }
        
        // Wait before connect attempt
        log_event("STRESS_WAIT", "Waiting before connection attempt");
        delay(STRESS_TEST_DISCONNECT_DELAY);
        
        // Attempt connection
        log_event("STRESS_CONNECT", "Attempting connection");
        bool success = attemptConnection(false);
        
        if (success) {
            Serial.printf("Cycle %d: SUCCESS - Connect time: %lu ms\n", 
                cycle, metrics.last_connect_time);
            
            // Stay connected for specified duration
            log_event("STRESS_HOLD", "Holding connection");
            
            unsigned long hold_start = millis();
            while (millis() - hold_start < STRESS_TEST_CONNECTED_DURATION) {
                // Sample RSSI during hold
                if (WiFi.status() == WL_CONNECTED) {
                    metrics.recordRSSI(WiFi.RSSI());
                }
                delay(500);
            }
        } else {
            Serial.printf("Cycle %d: FAILED\n", cycle);
        }
        
        // Print interim metrics
        logMetricsSummary();
    }
    
    // Print final results
    Serial.println("\n############################################");
    Serial.println("# STRESS TEST COMPLETE");
    Serial.println("############################################");
    printMetrics();
    
    // Determine pass/fail
    float success_rate = metrics.getSuccessRate();
    bool passed = success_rate >= 95.0f;
    
    Serial.println("\n============ TEST RESULT ============");
    if (passed) {
        Serial.printf("PASSED - Success rate: %.1f%% (target: >= 95%%)\n", success_rate);
    } else {
        Serial.printf("FAILED - Success rate: %.1f%% (target: >= 95%%)\n", success_rate);
    }
    Serial.println("=====================================\n");
}
```

**Verification**: 
- Function compiles
- Can run configurable stress test

---

## Step 9: Update setup() Function

### 9.1 Modify setup() for Phase 2

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace the `setup()` function with this version:

```cpp
// ============================================================================
// Setup Function (Phase 2)
// ============================================================================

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
    
    // Initialize metrics
    metrics.reset();
    
    // Initialize reconnection state
    resetReconnectState();
    
    Serial.println("\n=== OpenRemote Phase 2: WiFi Stability Test ===");
    Serial.println("Project: OpenRemote");
    Serial.println("Location: C:\\Users\\ian\\projects\\OpenRemote");
    Serial.printf("Stress Test Mode: %s\n", STRESS_TEST_MODE ? "ENABLED" : "DISABLED");
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.println("Starting WiFi stability test...\n");
    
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
    
    // Run stress test if enabled
    if (STRESS_TEST_MODE) {
        runStressTest();
        Serial.println("Stress test complete. Entering normal monitoring mode...\n");
        
        // Reconnect after stress test
        if (!test_state.connected) {
            attemptConnection(false);
        }
    } else {
        // Normal mode - just connect
        bool success = attemptConnection(false);
        
        if (success) {
            Serial.println("*** WiFi connection successful! ***\n");
        } else {
            Serial.println("*** WiFi connection failed! ***\n");
            Serial.println("Will retry via reconnection handler...\n");
        }
    }
}
```

**Verification**: 
- setup() compiles
- Stress test runs when enabled
- Normal mode still works

---

## Step 10: Update loop() Function

### 10.1 Modify loop() for Phase 2

**File**: `OpenRemote/src/main.cpp`

**Action**: Replace the `loop()` function with this version:

```cpp
// ============================================================================
// Loop Function (Phase 2)
// ============================================================================

void loop() {
    static unsigned long last_status_check = 0;
    static unsigned long last_metrics_print = 0;
    static unsigned long last_rssi_sample = 0;
    unsigned long current_time = millis();
    
    // Handle reconnection if needed
    if (!test_state.connected || WiFi.status() != WL_CONNECTED) {
        handleReconnection();
    } else {
        // Reset reconnect state when connected
        if (reconnect_state != RECONNECT_IDLE) {
            resetReconnectState();
        }
    }
    
    // Sample RSSI periodically when connected
    if (test_state.connected && (current_time - last_rssi_sample >= 5000)) {
        last_rssi_sample = current_time;
        if (WiFi.status() == WL_CONNECTED) {
            int8_t rssi = WiFi.RSSI();
            metrics.recordRSSI(rssi);
        }
    }
    
    // Check connection status periodically
    if (current_time - last_status_check >= STATUS_CHECK_INTERVAL_MS) {
        last_status_check = current_time;
        
        if (test_state.connected && WiFi.status() == WL_CONNECTED) {
            int8_t current_rssi = WiFi.RSSI();
            test_state.rssi = current_rssi;
            
            unsigned long uptime = (current_time - test_state.boot_time) / 1000;
            unsigned long session_time = 0;
            if (metrics.current_session_start > 0) {
                session_time = (current_time - metrics.current_session_start) / 1000;
            }
            
            char status_msg[256];
            snprintf(status_msg, sizeof(status_msg),
                "STATUS connected uptime=%lus session=%lus rssi=%d ip=%s heap=%d",
                uptime, session_time, current_rssi, 
                WiFi.localIP().toString().c_str(),
                ESP.getFreeHeap());
            log_event(status_msg);
        } else if (test_state.connected && WiFi.status() != WL_CONNECTED) {
            // Connection lost - event handler should catch this
            log_event("STATUS", "disconnected (detected in loop)");
            test_state.connected = false;
        }
    }
    
    // Print full metrics periodically (every 5 minutes)
    if (current_time - last_metrics_print >= 300000) {
        last_metrics_print = current_time;
        printMetrics();
    }
    
    delay(100);  // Small delay to prevent watchdog issues
}
```

**Verification**: 
- loop() compiles
- Reconnection handler is called
- RSSI sampling works
- Metrics printed periodically

---

## Step 11: Final Code Assembly

### 11.1 Complete File Structure

**File**: `OpenRemote/src/main.cpp`

**Action**: Verify the complete file contains all components in this order:

1. File header comment (updated to Phase 2)
2. Includes (`#include <Arduino.h>`, `#include <WiFi.h>`)
3. Configuration constants
4. Stress test configuration
5. `WiFiTestState` struct
6. `ConnectionMetrics` struct
7. `metrics` global variable
8. Reconnection state variables
9. Logging functions (`log_event`, `log_event_fmt`)
10. Metrics functions (`printMetrics`, `logMetricsSummary`)
11. `WiFiEvent` handler (enhanced)
12. `configureWiFi()` function
13. `scanNetworks()` function
14. `attemptConnection()` function (enhanced)
15. Reconnection state machine functions
16. `runStressTest()` function
17. `setup()` function (Phase 2)
18. `loop()` function (Phase 2)

**Action**: Update the file header to indicate Phase 2:

```cpp
/*
 * OpenRemote - Phase 2: WiFi Stability & Reconnection Test
 * 
 * Purpose: Test WiFi stability with reconnection logic and metrics
 * Project: OpenRemote (C:\Users\ian\projects\OpenRemote)
 * 
 * Features:
 * - Connection metrics tracking (success rate, timing, RSSI)
 * - Automatic reconnection with exponential backoff
 * - Stress testing capability (connect/disconnect cycles)
 * - Memory monitoring (heap tracking)
 * 
 * Based on: Phase 1 WiFi Test Firmware
 */
```

**Verification**: 
- All sections present
- File compiles without errors

---

## Step 12: Build and Test

### 12.1 Kill Existing Processes

**Action**: Run these commands:

```powershell
cd C:\Users\ian\projects\OpenRemote
taskkill /F /IM python.exe 2>$null
Start-Sleep -Seconds 3
```

### 12.2 Build Firmware

**Action**: Build the firmware:

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1
```

**Expected Output**:
- `[SUCCESS]` message
- No compilation errors

**Verification**: 
- Build succeeds
- No errors or critical warnings

### 12.3 Upload Firmware

**Action**: Upload to ESP32:

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1 -t upload
```

**Expected Output**:
- `[SUCCESS]` message
- `Hard resetting via RTS pin...`

### 12.4 Monitor Normal Mode

**Action**: Start the serial monitor:

```powershell
cd C:\Users\ian\projects\OpenRemote
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

**Expected Output** (normal mode):

```
=== OpenRemote Phase 2: WiFi Stability Test ===
Project: OpenRemote
Location: C:\Users\ian\projects\OpenRemote
Stress Test Mode: DISABLED
Free Heap: XXXXX bytes
Starting WiFi stability test...

[WiFi][00000XXX] INIT_START Configuring WiFi...
...
[WiFi][00000XXX] CONNECT_SUCCESS duration=XXXXms attempts=1 rssi=-XX ip=10.42.0.240 ...

=== WiFi CONNECTION SUCCESSFUL ===
...

[WiFi][00010000] STATUS connected uptime=10s session=Xs rssi=-XX ip=10.42.0.240 heap=XXXXX
[WiFi][00020000] STATUS connected uptime=20s session=XXs rssi=-XX ip=10.42.0.240 heap=XXXXX
```

---

## Step 13: Run Stress Test

### 13.1 Enable Stress Test Mode

**Action**: Modify `src/main.cpp` to enable stress test:

```cpp
#define STRESS_TEST_MODE true           // Set to true to enable stress testing
```

### 13.2 Rebuild and Upload

**Action**:

```powershell
cd C:\Users\ian\projects\OpenRemote
pio run -e esp32-s3-devkitc-1 -t upload
Start-Sleep -Seconds 2
pio device monitor -e esp32-s3-devkitc-1
```

### 13.3 Expected Stress Test Output

```
############################################
# WIFI STRESS TEST STARTING
# Cycles: 10
# Connected Duration: 5000 ms
# Disconnect Delay: 2000 ms
############################################

--- STRESS TEST CYCLE 1/10 ---
[WiFi][00000XXX] STRESS_DISCONNECT Disconnecting for test cycle
[WiFi][00000XXX] STRESS_WAIT Waiting before connection attempt
[WiFi][00000XXX] STRESS_CONNECT Attempting connection
[WiFi][00000XXX] CONNECT_START ssid=OpenPlotter attempt=1 reconnect=false
[WiFi][00000XXX] CONNECT_SUCCESS duration=XXXXms attempts=1 rssi=-XX ...
Cycle 1: SUCCESS - Connect time: XXXX ms
[WiFi][00000XXX] STRESS_HOLD Holding connection
[WiFi][00000XXX] METRICS attempts=1 success=1 fail=0 rate=100.0% avg_time=XXXXms heap=XXXXX

--- STRESS TEST CYCLE 2/10 ---
...

############################################
# STRESS TEST COMPLETE
############################################

========== CONNECTION METRICS ==========
Total Attempts:       10
Successful:           10
Failed:               0
Success Rate:         100.0%
-----------------------------------------
...
=========================================

============ TEST RESULT ============
PASSED - Success rate: 100.0% (target: >= 95%)
=====================================
```

---

## Step 14: Test Reconnection

### 14.1 Disable Stress Test Mode

**Action**: Set stress test back to false:

```cpp
#define STRESS_TEST_MODE false
```

### 14.2 Rebuild and Monitor

**Action**: Rebuild, upload, and monitor.

### 14.3 Simulate Disconnect

**Action**: While monitoring, trigger a disconnect by either:
1. Temporarily disable the WiFi AP
2. Or add a test command to force disconnect

**Expected Behavior**:
- `EVENT=STA_DISCONNECTED` logged
- Reconnection state machine activates
- `RECONNECT_INIT` logged
- `RECONNECT_ATTEMPT` logged
- Connection restored
- `RECONNECT_SUCCESS` logged

---

## Step 15: Testing and Verification

### 15.1 Test Checklist

**Action**: Perform these tests:

- [ ] **Normal Connection**: Connects successfully on boot
- [ ] **Metrics Tracking**: Metrics update correctly
- [ ] **Stress Test (10 cycles)**: >95% success rate
- [ ] **Reconnection**: Reconnects after simulated disconnect
- [ ] **Exponential Backoff**: Delay increases on repeated failures
- [ ] **Heap Stability**: No memory leaks (heap stable over time)
- [ ] **Long Duration**: Stable for 10+ minutes

### 15.2 Expected Test Results

| Test | Expected Result | Pass/Fail |
|------|----------------|-----------|
| Normal Connection | Connects within 15 seconds | [ ] |
| Metrics Tracking | All metrics populated | [ ] |
| Stress Test Success Rate | >= 95% | [ ] |
| Avg Connect Time | < 5000 ms | [ ] |
| Reconnection Works | Reconnects automatically | [ ] |
| Heap Stable | < 1KB variation over 10 min | [ ] |

---

## Step 16: Documentation and Approval

### 16.1 Document Results

**Action**: Create a test results document:

**File**: `OpenRemote/docs/phase2_test_results.md`

**Content**:
- Test date and time
- Stress test results (cycles, success rate, timing)
- Reconnection test results
- Heap memory observations
- Any issues encountered

### 16.2 Disable Stress Test for Production

**Action**: Ensure stress test is disabled:

```cpp
#define STRESS_TEST_MODE false
```

### 16.3 Approval Checklist

Before proceeding to Phase 3, verify:

- [ ] Stress test passes (>95% success rate)
- [ ] Reconnection works reliably
- [ ] Metrics are tracked correctly
- [ ] Heap memory is stable
- [ ] Code compiles without errors
- [ ] All tests pass
- [ ] Results documented

**Approval Required**: User confirms all items checked before proceeding to Phase 3

---

## Step 17: Prepare for Phase 3

### 17.1 Backup Phase 2 Code

**Action**: Create a backup:

```powershell
cd C:\Users\ian\projects\OpenRemote
Copy-Item src\main.cpp src\main.cpp.phase2_working
```

### 17.2 Document Phase 2 Completion

**Action**: Update this plan with:
- Completion date
- Test results summary
- Lessons learned
- Notes for Phase 3

---

## Success Criteria Summary

Phase 2 is complete when:

1. Connection metrics tracked accurately
2. Stress test: >95% success rate over 10 cycles
3. Average connect time < 5000 ms
4. Reconnection works automatically
5. Exponential backoff implemented
6. Heap memory stable (no leaks)
7. All tests pass
8. Results documented
9. Code reviewed and approved

---

## Next Steps

Once Phase 2 is complete and approved:

- **Phase 3**: Application Structure & WiFi Integration
  - Refactor WiFi code into separate module
  - Create clean application structure
  - Add configuration header
  - Prepare for display integration

---

## Files Modified/Created

| File | Purpose |
|------|---------|
| `OpenRemote/src/main.cpp` | Phase 2 WiFi stability firmware |
| `OpenRemote/src/main.cpp.phase1_backup` | Phase 1 backup |
| `OpenRemote/docs/plans/phase2_wifi_stability.md` | This plan file |
| `OpenRemote/docs/phase2_test_results.md` | Test results (created in Step 16) |

---

## Notes

- Stress test can be customized via configuration constants
- Reconnection uses exponential backoff to avoid flooding the network
- Heap monitoring helps detect memory leaks early
- Metrics provide baseline for comparison in later phases
- The reconnection state machine is event-driven for reliability

---

**End of Phase 2 Plan**
