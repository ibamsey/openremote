/*
 * OpenRemote SignalK WebSocket Client
 * 
 * Native ESP32 WebSocket client for SignalK marine data.
 * Handles WebSocket connection, JSON delta message parsing, automatic
 * subscriptions, and thread-safe data delivery via callbacks.
 * 
 * Features:
 * - Automatic path subscriptions from metadata binding table
 * - Connection health monitoring with zombie WiFi detection
 * 
 * See docs/design/signalk-to-display-dataflow.md for data flow details.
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

#ifndef SIGNALK_CLIENT_H
#define SIGNALK_CLIENT_H

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <esp_websocket_client.h>
#include <vector>
#include <functional>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "config.h"

// SignalK connection states
enum SignalKState {
    SK_DISCONNECTED = 0,
    SK_CONNECTING,
    SK_CONNECTED,
    SK_RECONNECTING,
    SK_ERROR
};

// SignalK data value structure
struct SignalKValue {
    String path;
    float value;
    String string_value;
    String source;
    unsigned long timestamp;
    bool valid;
    bool is_string;
    
    SignalKValue() : value(0.0f), timestamp(0), valid(false), is_string(false) {}
};

// Instrument data structure (thread-safe access)
// 
// HOW TO ADD A NEW VARIABLE:
// ============================
// 
// Step 1: Add field to InstrumentData struct below
//   - Add float field for numeric data (e.g., float water_temp_celsius;)
//   - Add corresponding bool valid flag (e.g., bool water_temp_valid;)
//   - Group related fields together (wind, navigation, depth, etc.)
//
// Step 2: Add conversion function (if needed)
//   - Edit src/user/signalk_conversions.cpp
//   - Add function: float convert_xxx_to_yyy(float x) { ... }
//   - Or use existing: convert_identity, convert_ms_to_knots, convert_rad_to_deg, etc.
//
// Step 3: Create widget in EEZ Studio
//   - Open instrument.eez-project in EEZ Studio
//   - Add label/widget to your screen
//   - Note the widget name (e.g., "ui_water_temp")
//
// Step 4: Add widget getter function
//   - Edit src/user/widget_getters.cpp
//   - Add: DEFINE_EEZ_WIDGET_GETTER(ui_water_temp)
//
// Step 5: Add metadata binding entry
//   - Edit src/user/signalk_bindings.cpp
//   - Add PROGMEM path: DEFINE_BINDING_PATH(water_temp, "environment.water.temperature")
//   - Add PROGMEM widget: DEFINE_BINDING_WIDGET(ui_water_temp)
//   - Add entry to bindings[] array:
//       BINDING_ENTRY(water_temp, ui_water_temp, convert_kelvin_to_celsius, 
//                    format_float1, unit_empty, false)
//   - In signalkBindingInit(), add wiring:
//       INIT_BINDING_WIRING_ELSEIF(water_temp, water_temp_celsius, water_temp_valid)
//   - In InstrumentData::reset() (src/signalk/signalk_client.cpp), add:
//       RESET_BINDING_FIELD(water_temp_celsius, water_temp_valid)
//
// Step 6: Rebuild and upload
//   - Build: pio run -e esp32-s3-devkitc-1 -j 1
//   - Upload: pio run -e esp32-s3-devkitc-1 -j 1 -t upload
//
// EXAMPLE: Adding water temperature
// ===================================
// 1. In this file, add to InstrumentData:
//      float water_temp_celsius;
//      bool water_temp_valid;
//
// 2. In signalk_conversions.cpp (already exists):
//      convert_kelvin_to_celsius() // already implemented
//
// 3. In EEZ Studio:
//      Create label widget named "ui_water_temp"
//
// 4. In widget_getters.cpp:
//      DEFINE_EEZ_WIDGET_GETTER(ui_water_temp)
//
// 5. In signalk_bindings.cpp:
//      DEFINE_BINDING_PATH(water_temp, "environment.water.temperature")
//      DEFINE_BINDING_WIDGET(ui_water_temp)
//      In bindings[]:
//        BINDING_ENTRY(water_temp, ui_water_temp, convert_kelvin_to_celsius,
//                     format_float1, unit_empty, false)
//      In signalkBindingInit():
//        INIT_BINDING_WIRING_ELSEIF(water_temp, water_temp_celsius, water_temp_valid)
//      In InstrumentData::reset():
//        RESET_BINDING_FIELD(water_temp_celsius, water_temp_valid)
//
// The system will automatically:
//   - Subscribe to the SignalK path
//   - Store incoming data in InstrumentData
//   - Update the widget every 500ms (or when data changes)
//   - Handle unit conversions and formatting
//
struct InstrumentData {
    // Wind data
    float aws_knots;        // Apparent wind speed
    float awa_degrees;      // Apparent wind angle
    float tws_knots;        // True wind speed
    float twd_degrees;      // True wind direction
    bool wind_valid;
    
    // Navigation data
    float sog_knots;        // Speed over ground
    float sog_max_knots;    // Maximum speed over ground
    float sog_avg_knots;    // Average speed over ground
    float cog_degrees;      // Course over ground
    float heading_degrees;  // Heading
    float latitude;
    float longitude;
    bool nav_valid;
    
    // Depth data
    float depth_meters;     // Depth below keel/transducer
    bool depth_valid;
    
    // Electrical data
    float battery_voltage;  // House battery voltage
    bool electrical_valid;
    
    // Date/Time data (formatted strings)
    char date_string[16];   // Format: "Ddd dd:mm:yy" (e.g., "Mon 26:01:26")
    char time_string[6];    // Format: "HH:MM" (24hr, BST adjusted)
    bool datetime_valid;
    
    // Metadata
    unsigned long last_update;
    
    InstrumentData() { reset(); }
    void reset();
};

// Callback types
typedef std::function<void(const String& path, const SignalKValue& value)> SignalKDataCallback;
typedef std::function<void(SignalKState state, const String& message)> SignalKStateCallback;

class SignalKClient {
public:
    SignalKClient();
    ~SignalKClient();
    
    // Initialization
    bool begin();
    void loop();
    void updateUIOverlay();  // Process deferred UI updates (call from main loop)
    
    // Connection management
    bool connect();
    void disconnect();
    bool isConnected() const { return _state == SK_CONNECTED; }
    SignalKState getState() const { return _state; }
    const char* getStateString() const;
    
    // Subscription management
    void addSubscription(const String& path);
    void subscribeToWindData();
    void subscribeToNavigationData();
    void subscribeToDepthData();
    void subscribeToElectricalData();
    
    // Callbacks
    void onDataReceived(SignalKDataCallback cb) { _data_callback = cb; }
    void onStateChange(SignalKStateCallback cb) { _state_callback = cb; }

private:
    // ESP32 WebSocket client
    esp_websocket_client_handle_t _ws_client;
    
    // Connection state
    SignalKState _state;
    unsigned long _last_connection_attempt;
    unsigned long _last_data_received;
    unsigned long _reconnect_delay;
    int _connection_attempts;
    
    // Data management
    std::vector<String> _subscribed_paths;
    
    // Thread safety
    SemaphoreHandle_t _data_mutex;
    
    // Callbacks
    SignalKDataCallback _data_callback;
    SignalKStateCallback _state_callback;
    
    // Internal methods
    void _setState(SignalKState new_state, const String& message);
    void _handleWebSocketEvent(int32_t event_id, void* event_data);
    void _handleMessage(const String& message);
    void _processDeltaMessage(JsonDocument& doc);
    void _sendSubscription();
    void _handleReconnection();
    void _checkDataStaleness();
    void _checkConnectionHealth();
    void _invalidateAllData();
    
    // Static event handler
    static void _staticEventHandler(void* handler_args, esp_event_base_t base, 
                                    int32_t event_id, void* event_data);
    static SignalKClient* _instance;
};

// Global instance
extern SignalKClient signalkClient;

#endif // SIGNALK_CLIENT_H
