/*
 * TikiRemote Configuration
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
#define WIFI_HOSTNAME "TikiRemote"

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

// ============================================================================
// Feature Flags
// ============================================================================

#define ENABLE_WIFI_METRICS 1
#define ENABLE_WIFI_STRESS_TEST 0  // Set to 1 to enable stress test on boot
#define WIFI_STRESS_TEST_CYCLES 10

#endif // CONFIG_H
