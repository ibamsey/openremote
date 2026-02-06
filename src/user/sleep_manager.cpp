/*
 * OpenRemote Sleep Manager Implementation
 * 
 * Handles deep sleep functionality for power saving.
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

#include "sleep_manager.h"
#include "config.h"
#include "display_manager.h"
#include "wifi_manager.h"
#include "signalk_client.h"
#include "button_handler.h"
#include "../ui/ui.h"
#include "../ui/screens.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_err.h>
#include <driver/gpio.h>
#include <lvgl.h>

// Forward declarations
extern DisplayManager displayManager;
extern SignalKClient signalkClient;
extern WiFiManager wifiManager;

// ============================================================================
// Sleep Manager Implementation
// ============================================================================

void sleepManagerInit(void) {
    Serial.println("[SLEEP] Sleep manager initialized");
    Serial.printf("[SLEEP] Wake button: GPIO %d (ENTER)\n", WAKEUP_BUTTON_PIN);
}

void sleepManagerCheckWakeReason(void) {
    esp_sleep_wakeup_cause_t wake_reason = esp_sleep_get_wakeup_cause();
    
    Serial.println("\n[SLEEP] ========================================");
    Serial.println("[SLEEP] Wake Reason Check");
    Serial.println("[SLEEP] ========================================");
    
    switch (wake_reason) {
        case ESP_SLEEP_WAKEUP_EXT0:
            Serial.println("[SLEEP] Woke from deep sleep: EXT0 (GPIO)");
            break;
        case ESP_SLEEP_WAKEUP_EXT1:
            Serial.println("[SLEEP] Woke from deep sleep: EXT1 (GPIO)");
            break;
        case ESP_SLEEP_WAKEUP_TIMER:
            Serial.println("[SLEEP] Woke from deep sleep: Timer");
            break;
        case ESP_SLEEP_WAKEUP_TOUCHPAD:
            Serial.println("[SLEEP] Woke from deep sleep: Touchpad");
            break;
        case ESP_SLEEP_WAKEUP_ULP:
            Serial.println("[SLEEP] Woke from deep sleep: ULP");
            break;
        case ESP_SLEEP_WAKEUP_GPIO:
            Serial.println("[SLEEP] Woke from deep sleep: GPIO");
            break;
        case ESP_SLEEP_WAKEUP_UART:
            Serial.println("[SLEEP] Woke from deep sleep: UART");
            break;
        default:
            Serial.println("[SLEEP] Woke from: Normal boot (not from sleep)");
            break;
    }
    
    Serial.println("[SLEEP] ========================================\n");
}

void sleepManagerRequestSleep(void) {
    Serial.println("\n[SLEEP] ========================================");
    Serial.println("[SLEEP] Entering Deep Sleep");
    Serial.println("[SLEEP] ========================================");
    
    // Step 0: Show sleep screen and update display
    Serial.println("[SLEEP] Step 0: Showing sleep screen...");
    if (displayManager.isReady()) {
        // Switch to sleep screen
        loadScreen(SCREEN_ID_SLEEP);
        
        // Process LVGL to render the sleep screen
        // Call lv_timer_handler multiple times to ensure all updates are processed
        for (int i = 0; i < 10; i++) {
            lv_timer_handler();
            delay(10);
        }
        
        // Trigger display refresh
        displayManager.refresh();
        
        // Wait for LVGL to flush the screen to the display
        // Process LVGL until the screen is flushed
        unsigned long flush_start = millis();
        while (!displayManager.isScreenFlushed() && (millis() - flush_start < 2000)) {
            lv_timer_handler();
            delay(10);
        }
        
        // Additional delay to ensure display update completes
        delay(500);
        Serial.println("[SLEEP] Sleep screen displayed");
    } else {
        Serial.println("[SLEEP] Display not ready, skipping sleep screen");
    }
    
    // Step 1: Disconnect SignalK WebSocket
    Serial.println("[SLEEP] Step 1: Disconnecting SignalK...");
    if (signalkClient.isConnected()) {
        signalkClient.disconnect();
        delay(500);  // Give time for disconnect to complete
    }
    Serial.println("[SLEEP] SignalK disconnected");
    
    // Step 2: Disconnect WiFi
    Serial.println("[SLEEP] Step 2: Disconnecting WiFi...");
    if (wifiManager.isConnected()) {
        wifiManager.disconnect();
        delay(500);
    }
    WiFi.disconnect(true);  // Disconnect and erase credentials
    WiFi.mode(WIFI_OFF);    // Turn off WiFi completely
    delay(100);
    
    // ESP32-S3 requires esp_wifi_stop() before deep sleep
    esp_wifi_stop();
    esp_wifi_deinit();
    delay(100);
    Serial.println("[SLEEP] WiFi disconnected and disabled");
    
    // Step 3: Hibernate E-Paper display
    Serial.println("[SLEEP] Step 3: Hibernating display...");
    if (displayManager.isReady()) {
        displayManager.hibernate();
        delay(200);  // Allow display to enter hibernate
    }
    Serial.println("[SLEEP] Display hibernated");
    
    // Step 4: Configure GPIO wakeup
    Serial.println("[SLEEP] Step 4: Configuring GPIO wakeup...");
    Serial.printf("[SLEEP] Wake on GPIO %d (LOW = pressed, active-low button)\n", WAKEUP_BUTTON_PIN);
    
    // Configure GPIO 5 (ENTER button) as wakeup source using EXT0
    // Button is active-low, so we wake on LOW level (0 = LOW level trigger)
    esp_err_t err = esp_sleep_enable_ext0_wakeup((gpio_num_t)WAKEUP_BUTTON_PIN, 0);
    if (err != ESP_OK) {
        Serial.printf("[SLEEP] ERROR: Failed to enable EXT0 wakeup: %d\n", err);
        Serial.println("[SLEEP] Trying alternative GPIO wakeup method...");
        // Try alternative method for ESP32-S3
        esp_sleep_enable_gpio_wakeup();
        gpio_wakeup_enable((gpio_num_t)WAKEUP_BUTTON_PIN, GPIO_INTR_LOW_LEVEL);
    }
    
    Serial.println("[SLEEP] GPIO wakeup configured");
    
    // Step 5: Final delay and enter deep sleep
    Serial.println("[SLEEP] Step 5: Entering deep sleep...");
    Serial.println("[SLEEP] Press ENTER button to wake");
    Serial.println("[SLEEP] ========================================\n");
    
    delay(500);  // Allow serial output to flush
    
    // Enter deep sleep - this does not return
    esp_deep_sleep_start();
    
    // This code should never be reached
    Serial.println("[SLEEP] ERROR: Deep sleep failed!");
}
