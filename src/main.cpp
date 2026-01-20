/*
 * TikiRemote - Marine Instrument Display
 * 
 * Phase 4: Display Integration
 * 
 * Main entry point with modular architecture.
 * - WiFi is handled by WiFiManager module.
 * - Display is handled by DisplayManager module.
 */

#include <Arduino.h>
#include "config.h"
#include "wifi_manager.h"
#include "display_manager.h"

// ============================================================================
// Global Instances
// ============================================================================

DisplayManager displayManager;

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
            Serial.printf("  Gateway: %s\n", WiFi.gatewayIP().toString().c_str());
            Serial.printf("  RSSI: %d dBm\n", wifiManager.getRSSI());
            Serial.printf("  Channel: %d\n", wifiManager.getChannel());
            Serial.printf("  MAC: %s\n", wifiManager.getMacAddress().c_str());
            Serial.println();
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
    Serial.println("[APP] Display flush complete");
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
    Serial.println("  Phase 4: Display Integration");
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
    
    // TODO: Phase 5 - Initialize SignalK client
    
    Serial.println("[INIT] Setup complete, entering main loop\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    static unsigned long last_status = 0;
    static unsigned long last_display_refresh = 0;
    unsigned long now = millis();
    
    // Handle WiFi (reconnection, status checks, RSSI sampling)
    wifiManager.loop();
    
    // Handle display updates
    if (display_initialized) {
        displayManager.loop();
    }
    
    // Periodic display refresh (every DISPLAY_UPDATE_INTERVAL_MS)
    if (display_initialized && now - last_display_refresh >= DISPLAY_UPDATE_INTERVAL_MS) {
        last_display_refresh = now;
        displayManager.refresh();
    }
    
    // Periodic application status (every 30 seconds)
    if (now - last_status >= 30000) {
        last_status = now;
        
        unsigned long uptime = (now - boot_time) / 1000;
        Serial.printf("[APP] Uptime: %lu s, Heap: %d/%d, WiFi: %s, Display: %s\n",
            uptime,
            ESP.getFreeHeap(),
            ESP.getMinFreeHeap(),
            wifiManager.isConnected() ? "Connected" : "Disconnected",
            displayManager.isReady() ? "Ready" : "Not Ready");
    }
    
    // TODO: Phase 5 - Handle SignalK data
    
    delay(10);
}
