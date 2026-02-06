/*
 * OpenRemote Wind Widget Development Test Harness
 * 
 * Minimal test environment for wind widget development.
 * - Display initialization only
 * - Static mock wind data
 * - No WiFi/SignalK dependencies
 * - Fast compile and iteration
 * 
 * This file is part of OpenRemote.
 * Copyright (C) 2026 Ian Bamsey
 * 
 * OpenRemote is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * OpenRemote is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with OpenRemote. If not, see <https://www.gnu.org/licenses/>.
 */

#include <Arduino.h>
#include <lvgl.h>
#include "config.h"
#include "display_manager.h"
#include "user/wind_widget.h"

// ============================================================================
// Global Instances
// ============================================================================

DisplayManager displayManager;

// ============================================================================
// Display Callbacks
// ============================================================================

void onDisplayStateChange(DisplayState state) {
    const char* state_names[] = {
        "UNINITIALIZED", "INITIALIZING", "READY", "BUSY", "ERROR"
    };
    Serial.printf("[DISPLAY] State: %s\n", state_names[state]);
}

void onDisplayFlushComplete() {
    // Display flush complete
}

// ============================================================================
// Setup
// ============================================================================

void setup() {
    Serial.begin(115200);
    delay(1000);
    
    Serial.println("\n========================================");
    Serial.println("  OpenRemote - Wind Widget Dev");
    Serial.println("========================================\n");
    
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.println();
    
    // Initialize display
    Serial.println("[INIT] Starting display manager...");
    displayManager.onStateChange(onDisplayStateChange);
    displayManager.onFlushComplete(onDisplayFlushComplete);
    
    if (displayManager.begin()) {
        Serial.println("[INIT] Display ready!");
        Serial.printf("[INIT] Display size: %dx%d\n", DISPLAY_WIDTH, DISPLAY_HEIGHT);
    } else {
        Serial.println("[INIT] ERROR: Display initialization failed");
        return;
    }
    
    // Initialize wind widget
    Serial.println("[INIT] Creating wind widget...");
    lv_obj_t *wind_widget = wind_widget_create(lv_screen_active());
    if (wind_widget != nullptr) {
        Serial.println("[INIT] Wind widget created");
        
        // Set initial mock data
        wind_widget_set_awa(wind_widget, 90.0f);  // Wind from starboard
        wind_widget_set_aws(wind_widget, 12.5f);  // 12.5 knots
        wind_widget_set_tws(wind_widget, 10.0f);  // 10.0 knots
        wind_widget_set_mode(wind_widget, false); // AWS mode
    } else {
        Serial.println("[INIT] ERROR: Wind widget creation failed");
    }
    
    Serial.printf("Free Heap after init: %d bytes\n\n", ESP.getFreeHeap());
    Serial.println("[INIT] Setup complete, entering main loop\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    static unsigned long last_update = 0;
    static float test_angle = 0.0f;
    unsigned long now = millis();
    
    // Handle display updates
    displayManager.loop();
    
    // Animate wind angle for testing (every 100ms)
    if (now - last_update >= 100) {
        last_update = now;
        
        // Find wind widget (simple - just get first child for now)
        lv_obj_t *screen = lv_screen_active();
        lv_obj_t *wind_widget = lv_obj_get_child(screen, 0);
        
        if (wind_widget != nullptr) {
            // Animate angle from 0 to 360 degrees
            test_angle += 1.0f;
            if (test_angle >= 360.0f) {
                test_angle = 0.0f;
            }
            
            wind_widget_set_awa(wind_widget, test_angle);
        }
    }
    
    delay(10);
}
