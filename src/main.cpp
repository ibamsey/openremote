/*
 * TikiRemote - Marine Instrument Display
 * 
 * Phase 5: SignalK Integration
 * 
 * Main entry point with modular architecture.
 * - WiFi is handled by WiFiManager module.
 * - Display is handled by DisplayManager module.
 * - SignalK is handled by SignalKClient module.
 */

#include <Arduino.h>
#include "config.h"
#include "wifi_manager.h"
#include "display_manager.h"
#include "signalk_client.h"

// ============================================================================
// Global Instances
// ============================================================================

DisplayManager displayManager;
// signalkClient is a global defined in signalk_client.cpp

// ============================================================================
// Application State
// ============================================================================

unsigned long boot_time = 0;
bool display_initialized = false;
bool signalk_initialized = false;

// ============================================================================
// WiFi Callbacks
// ============================================================================

void onWiFiStateChange(WiFiConnectionState state, const char* message) {
    switch (state) {
        case WIFI_STATE_CONNECTED:
            Serial.println("\n✓ WiFi Connected");
            Serial.printf("  IP: %s\n", wifiManager.getIP().toString().c_str());
            Serial.printf("  Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
            Serial.printf("  RSSI: %d dBm\n", wifiManager.getRSSI());
            Serial.printf("  Channel: %d\n", wifiManager.getChannel());
            Serial.printf("  MAC: %s\n", wifiManager.getMacAddress().c_str());
            Serial.println();
            
            // Auto-connect to SignalK when WiFi connects
            if (signalk_initialized && !signalkClient.isConnected()) {
                Serial.println("[APP] WiFi up - connecting to SignalK...");
                signalkClient.connect();
            }
            break;
            
        case WIFI_STATE_DISCONNECTED:
            Serial.println("\n✗ WiFi Disconnected\n");
            break;
            
        case WIFI_STATE_RECONNECTING:
            Serial.println("\n⟳ WiFi Reconnecting...\n");
            break;
            
        case WIFI_STATE_ERROR:
            Serial.printf("\n⚠ WiFi Error: %s\n\n", message);
            break;
            
        default:
            break;
    }
}

// ============================================================================
// Display Callbacks
// ============================================================================

void onDisplayStateChange(DisplayState state) {
    const char* state_names[] = {
        "UNINITIALIZED", "INITIALIZING", "READY", "BUSY", "ERROR"
    };
    Serial.printf("[APP] Display state: %s\n", state_names[state]);
}

void onDisplayFlushComplete() {
    // Reduced logging - only log occasionally
}

// ============================================================================
// SignalK Callbacks
// ============================================================================

void onSignalKData(const String& path, const SignalKValue& value) {
    // Log received data (can be disabled for production)
#if DEBUG_SIGNALK
    if (!value.is_string) {
        Serial.printf("[SK] %s = %.2f\n", path.c_str(), value.value);
    }
#endif
}

void onSignalKStateChange(SignalKState state, const String& message) {
    switch (state) {
        case SK_CONNECTED:
            Serial.println("✓ SignalK Connected");
            break;
        case SK_DISCONNECTED:
            Serial.println("✗ SignalK Disconnected");
            break;
        case SK_RECONNECTING:
            Serial.println("⟳ SignalK Reconnecting...");
            break;
        case SK_ERROR:
            Serial.printf("⚠ SignalK Error: %s\n", message.c_str());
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
    Serial.println("  TikiRemote - Marine Instrument Display");
    Serial.println("  Phase 5: SignalK Integration");
    Serial.println("========================================\n");
    
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("Min Free Heap: %d bytes\n", ESP.getMinFreeHeap());
    Serial.println();
    
    // ========================================================================
    // Initialize Display (before WiFi to see status on screen)
    // ========================================================================
    Serial.println("[INIT] Starting display manager...");
    displayManager.onStateChange(onDisplayStateChange);
    displayManager.onFlushComplete(onDisplayFlushComplete);
    
    if (displayManager.begin()) {
        display_initialized = true;
        Serial.println("[INIT] Display ready!");
        Serial.printf("[INIT] Display size: %dx%d\n", DISPLAY_WIDTH, DISPLAY_HEIGHT);
    } else {
        Serial.println("[INIT] WARNING: Display initialization failed");
    }
    
    Serial.printf("Free Heap after display: %d bytes\n\n", ESP.getFreeHeap());
    
    // ========================================================================
    // Initialize WiFi
    // ========================================================================
    Serial.println("[INIT] Starting WiFi manager...");
    wifiManager.setConnectionCallback(onWiFiStateChange);
    wifiManager.begin();
    
#if ENABLE_WIFI_STRESS_TEST
    Serial.println("\n[TEST] Running WiFi stress test...");
    wifiManager.runStressTest(WIFI_STRESS_TEST_CYCLES);
#endif
    
    if (wifiManager.isConnected()) {
        Serial.println("[INIT] WiFi ready!");
    } else {
        Serial.println("[INIT] WiFi will reconnect in background");
    }
    
    Serial.printf("Free Heap after WiFi: %d bytes\n\n", ESP.getFreeHeap());
    
    // ========================================================================
    // Initialize SignalK Client
    // ========================================================================
    Serial.println("[INIT] Starting SignalK client...");
    signalkClient.onDataReceived(onSignalKData);
    signalkClient.onStateChange(onSignalKStateChange);
    
    if (signalkClient.begin()) {
        signalk_initialized = true;
        Serial.println("[INIT] SignalK client initialized");
        
        // Connect to SignalK server if WiFi is already connected
        if (wifiManager.isConnected()) {
            signalkClient.connect();
        }
    } else {
        Serial.println("[INIT] WARNING: SignalK initialization failed");
    }
    
    Serial.printf("Free Heap after SignalK: %d bytes\n\n", ESP.getFreeHeap());
    
    Serial.println("[INIT] Setup complete, entering main loop\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    static unsigned long last_status = 0;
    static unsigned long last_display_refresh = 0;
    static unsigned long last_signalk_status = 0;
    unsigned long now = millis();
    
    // Handle WiFi (reconnection, status checks, RSSI sampling)
    wifiManager.loop();
    
    // Handle SignalK (reconnection, data staleness)
    if (signalk_initialized) {
        signalkClient.loop();
    }
    
    // Handle display updates
    if (display_initialized) {
        displayManager.loop();
    }
    
    // Periodic display refresh (every DISPLAY_UPDATE_INTERVAL_MS)
    if (display_initialized && now - last_display_refresh >= DISPLAY_UPDATE_INTERVAL_MS) {
        last_display_refresh = now;
        displayManager.refresh();
    }
    
    // Periodic SignalK data summary (every 10 seconds)
    if (signalk_initialized && signalkClient.isConnected() && now - last_signalk_status >= 10000) {
        last_signalk_status = now;
        
        InstrumentData data = signalkClient.getInstrumentData();
        if (data.wind_valid || data.nav_valid || data.depth_valid) {
            Serial.println("[INSTRUMENTS]");
            if (data.wind_valid) {
                Serial.printf("  Wind: %.1f kt @ %.0f° (AWS/AWA)\n", data.aws_knots, data.awa_degrees);
            }
            if (data.nav_valid) {
                Serial.printf("  Nav: %.1f kt @ %.0f° (SOG/COG)\n", data.sog_knots, data.cog_degrees);
            }
            if (data.depth_valid) {
                Serial.printf("  Depth: %.1f m\n", data.depth_meters);
            }
        }
    }
    
    // Periodic application status (every 30 seconds)
    if (now - last_status >= 30000) {
        last_status = now;
        
        unsigned long uptime = (now - boot_time) / 1000;
        Serial.printf("[APP] Uptime: %lu s, Heap: %d/%d, WiFi: %s, SK: %s, Display: %s\n",
            uptime,
            ESP.getFreeHeap(),
            ESP.getMinFreeHeap(),
            wifiManager.isConnected() ? "OK" : "--",
            signalkClient.isConnected() ? "OK" : "--",
            displayManager.isReady() ? "OK" : "--");
    }
    
    delay(10);
}
