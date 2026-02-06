/*
 * OpenRemote Configuration
 * 
 * Central configuration file for all settings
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

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================================
// WiFi Configuration
// ============================================================================
//
// ⚠️ SECURITY WARNING: Change default password before deployment!
// The default password "12345678" is for development only and MUST be changed
// in production environments. Using default credentials is a security risk.
//

#define WIFI_SSID "OpenPlotter"
// ⚠️ CHANGE THIS PASSWORD: Default "12345678" is for development only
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
// SignalK Configuration
// ============================================================================

#define SIGNALK_HOST "10.42.0.1"
#define SIGNALK_PORT 3000
#define SIGNALK_PATH "/signalk/v1/stream"

// Connection settings
#define SIGNALK_RECONNECT_DELAY_MS 2000
#define SIGNALK_RECONNECT_MAX_DELAY_MS 30000
#define SIGNALK_MAX_RECONNECT_ATTEMPTS 10
#define SIGNALK_JSON_BUFFER_SIZE 2048

// Subscription settings
#define SIGNALK_SUBSCRIPTION_PERIOD_MS 500
#define SIGNALK_MIN_SUBSCRIPTION_PERIOD_MS 100
#define SIGNALK_DATA_STALE_THRESHOLD_MS 60000

// Connection health check - force reconnect if no data received for this long
#define SIGNALK_CONNECTION_TIMEOUT_MS 30000

// Data subscriptions (1 = enabled, 0 = disabled)
#define SIGNALK_ENABLE_WIND_DATA 1
#define SIGNALK_ENABLE_NAV_DATA 1
#define SIGNALK_ENABLE_DEPTH_DATA 1

// ============================================================================
// Display Configuration
// ============================================================================

// E-Paper display dimensions (CrowPanel 5.79" GDEY0579T93)
#define DISPLAY_WIDTH 792
#define DISPLAY_HEIGHT 272
#define DISPLAY_UPDATE_INTERVAL_MS 5000

// E-Paper pin assignments
#define EPD_CS_PIN 45
#define EPD_DC_PIN 46
#define EPD_RST_PIN 47
#define EPD_BUSY_PIN 48
#define EPD_POWER_PIN 7

// LVGL buffer configuration
// E-paper specific: 1-bit color depth, double buffered for partial updates
#define LVGL_BUFFER_SIZE ((DISPLAY_WIDTH * DISPLAY_HEIGHT / 8) + 8)

// ============================================================================
// Debug Configuration
// ============================================================================

#define DEBUG_WIFI 1
#define DEBUG_SIGNALK 1
#define DEBUG_DISPLAY 1
#define DEBUG_BUTTONS 0      // Button state polling debug (dev only)
#define DEBUG_INSTRUMENTS 0  // Instrument data verbose logging (dev only)

// ============================================================================
// Feature Flags
// ============================================================================

#define ENABLE_WIFI_METRICS 1
#define ENABLE_WIFI_STRESS_TEST 0  // Set to 1 to enable stress test on boot
#define WIFI_STRESS_TEST_CYCLES 10

// ============================================================================
// Deep Sleep Configuration
// ============================================================================

#define SLEEP_HOLD_THRESHOLD_MS  2000   // Hold ENTER for 2s to sleep
#define WAKEUP_BUTTON_PIN        BUTTON_ENTER_PIN  // GPIO 5

#endif // CONFIG_H
