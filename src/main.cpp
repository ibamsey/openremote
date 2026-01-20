/*
 * TikiRemote - Marine Instrument Display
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
// Setup
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    boot_time = millis();
    
    Serial.println("\n========================================");
    Serial.println("  TikiRemote - Marine Instrument Display");
    Serial.println("  Phase 3: Application Structure");
    Serial.println("========================================\n");
    
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("Min Free Heap: %d bytes\n", ESP.getMinFreeHeap());
    Serial.println();
    
    // Initialize WiFi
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
    
    // Handle WiFi (reconnection, status checks, RSSI sampling)
    wifiManager.loop();
    
    // Periodic application status (every 30 seconds)
    if (now - last_status >= 30000) {
        last_status = now;
        
        unsigned long uptime = (now - boot_time) / 1000;
        Serial.printf("[APP] Uptime: %lu s, Heap: %d/%d, WiFi: %s\n",
            uptime,
            ESP.getFreeHeap(),
            ESP.getMinFreeHeap(),
            wifiManager.isConnected() ? "Connected" : "Disconnected");
    }
    
    // TODO: Phase 4 - Handle display updates
    // TODO: Phase 5 - Handle SignalK data
    
    delay(10);
}
