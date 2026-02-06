/*
 * OpenRemote Main Application
 * 
 * Main entry point with modular architecture.
 * 
 * Coordinates initialization and main loop for:
 * - WiFi connection management (WiFiManager)
 * - E-paper display and LVGL (DisplayManager)
 * - SignalK WebSocket client (SignalKClient)
 * - Instrument data processing and UI updates (InstrumentData)
 * - Button handling and sleep management
 * 
 * See docs/overview.md for architecture overview.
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
#include <WiFi.h>
#include <lvgl.h>  // Ensure LVGL is linked
#include "config.h"
#include "wifi_manager.h"
#include "display_manager.h"
#include "signalk_client.h"
#include "instrument_data.h"
#include "button_handler.h"
#include "sleep_manager.h"
#include "user/boot_console.h"
#include "user/wind_widget.h"
#include "user/screen_extensions.h"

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
bool post_wifi_initialized = false;

static BootConsole bootConsole;
static bool boot_console_active = true;
static bool post_wifi_init_pending = false;
static unsigned long post_wifi_init_ready_at_ms = 0;
static unsigned long last_boot_fail_render_ms = 0;
static bool boot_console_display_ready = false;
static bool buttons_initialized = false;

// Forward declarations (used by WiFi-first deferred init helper)
void onDisplayStateChange(DisplayState state);
void onDisplayFlushComplete();
void onSignalKData(const String& path, const SignalKValue& value);
void onSignalKStateChange(SignalKState state, const String& message);
void onButtonEvent(const ButtonEvent* event);

// ============================================================================
// Button Callback
// ============================================================================

void onButtonEvent(const ButtonEvent* event) {
    // Debug: log all events received
    const char* btn_names[] = {"NONE", "UP", "DOWN", "ENTER"};
    const char* evt_names[] = {"NONE", "PRESSED", "RELEASED", "HELD", "REPEAT", "SLEEP_REQUEST"};
    Serial.printf("[APP] Button callback: %s %s (held %lums)\n", 
        btn_names[event->button], evt_names[event->event], event->duration_ms);
    
    // Handle sleep request (4-second hold on ENTER)
    if (event->event == BUTTON_EVENT_SLEEP_REQUEST && event->button == BUTTON_ENTER) {
        Serial.println("[APP] Sleep requested - entering deep sleep");
        Serial.flush();  // Ensure output is sent
        sleepManagerRequestSleep();
        return;  // This should never return, but just in case
    }
    
    // Only handle PRESSED events for now (immediate response)
    if (event->event != BUTTON_EVENT_PRESSED) return;
    
    // Get the wind widget
    lv_obj_t* wind_widget = get_wind_widget();
    if (wind_widget == nullptr) {
        Serial.println("[APP] Button pressed but wind widget not available");
        return;
    }
    
    switch (event->button) {
        case BUTTON_UP:
        case BUTTON_DOWN:
            // Toggle wind speed display between AWS and TWS
            wind_widget_toggle_mode(wind_widget);
            Serial.printf("[APP] Wind speed mode: %s\n", 
                wind_widget_get_mode(wind_widget) ? "TWS" : "AWS");
            break;
            
        case BUTTON_ENTER:
            // Reserved for future menu functionality
            Serial.println("[APP] ENTER pressed (reserved for menu)");
            break;
            
        default:
            break;
    }
}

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
            
            // If we're still on the boot console, schedule the full UI bring-up.
            // Avoid doing heavy work in this callback (WiFi task timing sensitive).
            if (boot_console_active) {
                post_wifi_init_pending = true;
                post_wifi_init_ready_at_ms = millis() + 1000;
                bootConsole.setStatus("WiFi: connected (UI in 1s)...", true);
                Serial.println("[APP] WiFi connected - starting UI in 1s");
            } else {
                // Auto-connect to SignalK when WiFi connects
                if (signalk_initialized && !signalkClient.isConnected()) {
                    Serial.println("[APP] WiFi up - connecting to SignalK...");
                    signalkClient.connect();
                }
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

static void onWiFiProgress(const char* stage, const char* details, int progress_percent, int8_t rssi) {
    (void)progress_percent;
    if (!boot_console_active) return;

    // Keep screen updates rare during WiFi handshake.
    // IMPORTANT: We may not even have the display initialized yet. We buffer lines and only
    // start rendering once the minimal display is brought up (after a delay, if needed).
    bool render_now = false;
    if (boot_console_display_ready) {
        if (strcmp(stage, "CONNECTED") == 0) {
            render_now = true;
        } else if (strcmp(stage, "FAILED") == 0) {
            const unsigned long now = millis();
            if (now - last_boot_fail_render_ms > 30000) { // at most once per 30s
                last_boot_fail_render_ms = now;
                render_now = true;
            }
        }
    }

    // Keep lines short to fit a single line on e-paper (no wrapping).
    String line = String("[WiFi] ") + stage;
    if (rssi != 0) {
        line += " rssi=";
        line += String((int)rssi);
    }
    // Only include verbose details when rendering final success/failure (and display is ready).
    if ((strcmp(stage, "CONNECTED") == 0 || strcmp(stage, "FAILED") == 0) && details && strlen(details) > 0) {
        bootConsole.logLine(line, false);
        bootConsole.logLine(String(details), render_now);
    } else {
        bootConsole.logLine(line, render_now);
    }

    if (strcmp(stage, "SCANNING") == 0) bootConsole.setStatus("WiFi: scanning...", false);
    if (strcmp(stage, "CONNECTING") == 0) bootConsole.setStatus("WiFi: connecting...", false);
    if (strcmp(stage, "TARGET_FOUND") == 0) bootConsole.setStatus("WiFi: AP found", false);
    if (strcmp(stage, "CONNECTED") == 0) bootConsole.setStatus("WiFi: connected", render_now);
    if (strcmp(stage, "FAILED") == 0) bootConsole.setStatus("WiFi: failed (retrying)", render_now);
}

// ============================================================================
// Post-WiFi initialization (WiFi-first boot)
// ============================================================================

static void initAfterWiFiUp() {
    // Only run once
    if (post_wifi_initialized) return;

    // Require a real IP address before doing any display/LVGL work
    if (WiFi.status() != WL_CONNECTED) return;
    if (WiFi.localIP() == IPAddress(0, 0, 0, 0)) return;

    // If boot console is active, delay full UI bring-up to avoid interfering with WiFi.
    if (boot_console_active) {
        if (!post_wifi_init_pending) {
            post_wifi_init_pending = true;
            post_wifi_init_ready_at_ms = millis() + 1000;
            bootConsole.setStatus("WiFi: connected (UI in 1s)...", true);
        }
        if ((long)(millis() - post_wifi_init_ready_at_ms) < 0) {
            return;
        }
    }

    post_wifi_initialized = true;

    // ========================================================================
    // Initialize Display (deferred until WiFi is up)
    // ========================================================================
    Serial.println("[INIT] WiFi up - starting display manager...");
    displayManager.onStateChange(onDisplayStateChange);
    displayManager.onFlushComplete(onDisplayFlushComplete);

    // If we already did minimal display init for the boot console, this will only
    // initialize LVGL+EEZ on top of existing hardware init.
    if (displayManager.begin()) {
        display_initialized = true;
        Serial.println("[INIT] Display ready!");
        Serial.printf("[INIT] Display size: %dx%d\n", DISPLAY_WIDTH, DISPLAY_HEIGHT);
    } else {
        Serial.println("[INIT] WARNING: Display initialization failed");
    }

    // Initialize instrument data handler (needs LVGL/objects to exist for some extensions)
    instrumentDataInit();

    // Initialize button handler (after display so UI can respond)
    buttonHandlerInit();
    buttonHandlerSetCallback(onButtonEvent);
    buttons_initialized = true;
    
    // Initialize sleep manager (after buttons)
    sleepManagerInit();

    Serial.printf("Free Heap after display: %d bytes\n\n", ESP.getFreeHeap());

    // ========================================================================
    // Initialize SignalK Client (deferred until WiFi is up)
    // ========================================================================
    Serial.println("[INIT] WiFi up - starting SignalK client...");
    signalkClient.onDataReceived(onSignalKData);
    signalkClient.onStateChange(onSignalKStateChange);

    if (signalkClient.begin()) {
        signalk_initialized = true;
        Serial.println("[INIT] SignalK client initialized");
        signalkClient.connect();
    } else {
        Serial.println("[INIT] WARNING: SignalK initialization failed");
    }

    Serial.printf("Free Heap after SignalK: %d bytes\n\n", ESP.getFreeHeap());

    boot_console_active = false;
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
    // Handle datetime as string (special case)
    if (path == "navigation.datetime" && value.is_string) {
        Serial.printf("[SK] navigation.datetime = %s\n", value.string_value.c_str());
        extern void instrumentDataHandleDateTime(const String& utc_datetime_string);
        instrumentDataHandleDateTime(value.string_value);
    } else {
        // Route data to instrument handler for UI updates
        instrumentDataHandleSignalK(path, value);
    }
    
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
            // Invalidate instrument data when disconnected
            instrumentDataInvalidate();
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
    Serial.println("  OpenRemote - Marine Instrument Display");
    Serial.println("  Phase 7: Extended Instrument Display");
    Serial.println("========================================\n");
    
    // Check wake reason (if woke from deep sleep)
    // This is just a register read, doesn't affect WiFi timing
    sleepManagerCheckWakeReason();
    
    Serial.printf("Free Heap: %d bytes\n", ESP.getFreeHeap());
    Serial.printf("Min Free Heap: %d bytes\n", ESP.getMinFreeHeap());
    Serial.println();
    
    // ========================================================================
    // Initialize WiFi (boot console stays up until connected)
    // ========================================================================
    Serial.println("[INIT] Starting WiFi manager...");
    wifiManager.setConnectionCallback(onWiFiStateChange);
    wifiManager.setProgressCallback(onWiFiProgress);
    bootConsole.showHeader("OpenRemote");
    bootConsole.setStatus("WiFi: starting...", false);
    bootConsole.logLine("Booting...", false);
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

    Serial.println("[INIT] Setup complete (WiFi-first), entering main loop\n");
}

// ============================================================================
// Main Loop
// ============================================================================

void loop() {
    static unsigned long last_status = 0;
    static unsigned long last_display_refresh = 0;
    static unsigned long last_ui_update = 0;
    unsigned long now = millis();
    
    // Handle WiFi (reconnection, status checks, RSSI sampling)
    wifiManager.loop();
    
    // Handle button input (debouncing, event generation)
    if (buttons_initialized) {
        buttonHandlerLoop();
        
        // Debug: periodically show button states
#if DEBUG_BUTTONS
        static unsigned long last_btn_debug = 0;
        if (now - last_btn_debug >= 5000) {
            last_btn_debug = now;
            Serial.printf("[BTN] States: UP=%d DOWN=%d ENTER=%d (raw: %d %d %d)\n",
                buttonHandlerIsPressed(BUTTON_UP),
                buttonHandlerIsPressed(BUTTON_DOWN),
                buttonHandlerIsPressed(BUTTON_ENTER),
                digitalRead(4), digitalRead(6), digitalRead(5));
        }
#endif
    }

    // Bring up a minimal boot console screen only if WiFi isn't up quickly.
    // This avoids any e-paper work during the critical initial WiFi handshake.
    if (boot_console_active && !boot_console_display_ready && !wifiManager.isConnected()) {
        if (millis() > 3000) {
            Serial.println("[BOOT] WiFi not connected after 3s - starting minimal display console...");
            displayManager.onStateChange(onDisplayStateChange);
            displayManager.onFlushComplete(onDisplayFlushComplete);
            if (displayManager.beginMinimal()) {
                display_initialized = true;
                bootConsole.begin(displayManager.getGxEPD2Display());
                boot_console_display_ready = true;
                bootConsole.setStatus("WiFi: connecting...", true); // first render
            } else {
                Serial.println("[BOOT] WARNING: Display minimal init failed");
                boot_console_active = false;
            }
        }
    }

    // If WiFi is up and we have an IP, initialize the rest of the app (once)
    initAfterWiFiUp();
    
    // Handle SignalK (reconnection, data staleness)
    if (signalk_initialized) {
        signalkClient.loop();
    }
    
    // Minimize UI work while WiFi is not connected to avoid timing pressure
    bool wifi_connected = wifiManager.isConnected();
    bool allow_ui_updates = wifi_connected || instrumentDataIsValid();
    
    // Handle display updates only when we have data or WiFi is up
    if (display_initialized && allow_ui_updates) {
        displayManager.loop();
    }
    
    // Update instrument UI (every 500ms when connected/valid)
    if (display_initialized && signalk_initialized && allow_ui_updates
        && now - last_ui_update >= 500) {
        last_ui_update = now;
        instrumentDataUpdateUI();
    }
    
    // Periodic display refresh (every DISPLAY_UPDATE_INTERVAL_MS)
    if (display_initialized && allow_ui_updates
        && now - last_display_refresh >= DISPLAY_UPDATE_INTERVAL_MS) {
        last_display_refresh = now;
        displayManager.refresh();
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
