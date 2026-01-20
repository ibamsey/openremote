/*
 * TikiRemote - Phase 2: WiFi Stability & Reconnection Test
 * 
 * Purpose: Test WiFi stability with reconnection logic and metrics
 * Project: TikiRemote (C:\Users\ian\projects\TikiRemote)
 * 
 * Features:
 * - Connection metrics tracking (success rate, timing, RSSI)
 * - Automatic reconnection with exponential backoff
 * - Stress testing capability (connect/disconnect cycles)
 * - Memory monitoring (heap tracking)
 * 
 * Based on: Phase 1 WiFi Test Firmware
 */

#include <Arduino.h>
#include <WiFi.h>

// ============================================================================
// Configuration Constants
// ============================================================================

#define SSID_NAME "OpenPlotter"
#define SSID_PASSWORD "12345678"
#define WIFI_CONNECT_TIMEOUT_MS 15000  // 15 seconds
#define STATUS_CHECK_INTERVAL_MS 10000  // Check status every 10 seconds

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

// ============================================================================
// Test State Tracking
// ============================================================================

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

// Forward declarations
void log_event(const char* event, const char* details = "");
bool scanNetworks();
bool attemptConnection(bool is_reconnect = false);

void resetReconnectState() {
    reconnect_state = RECONNECT_IDLE;
    reconnect_attempt_count = 0;
    reconnect_current_delay = RECONNECT_DELAY_MS;
    reconnect_next_attempt_time = 0;
}

// ============================================================================
// Logging Helper Functions
// ============================================================================

void log_event(const char* event, const char* details) {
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

// ============================================================================
// WiFi Configuration Function
// ============================================================================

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
    WiFi.setHostname("TikiRemote-WiFi-Test");
    
    // Log configuration
    char config_msg[256];
    snprintf(config_msg, sizeof(config_msg), 
        "CONFIG mode=STA sleep=OFF autoReconnect=OFF autoConnect=OFF hostname=TikiRemote-WiFi-Test");
    log_event(config_msg);
    
    log_event("INIT_COMPLETE", "WiFi configured");
}

// ============================================================================
// Network Scanning Function
// ============================================================================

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

// ============================================================================
// Connection Attempt Function (Enhanced with Metrics)
// ============================================================================

bool attemptConnection(bool is_reconnect) {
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

// ============================================================================
// Reconnection Handler
// ============================================================================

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
            
        case RECONNECT_ATTEMPTING: {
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
        }
            
        case RECONNECT_SUCCESS:
            // Already handled above
            resetReconnectState();
            break;
            
        case RECONNECT_FAILED:
            // Will be reset when scan succeeds or timeout
            break;
    }
}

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
    
    Serial.println("\n=== TikiRemote Phase 2: WiFi Stability Test ===");
    Serial.println("Project: TikiRemote");
    Serial.println("Location: C:\\Users\\ian\\projects\\TikiRemote");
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
