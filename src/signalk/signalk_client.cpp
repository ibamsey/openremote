/*
 * OpenRemote SignalK Client Implementation
 * 
 * WebSocket client for SignalK marine data server.
 * Handles connection, subscriptions, JSON parsing, and thread-safe data caching.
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

#include "signalk_client.h"
#include "signalk_binding.h"
#include "signalk_binding_macros.h"
#include "wifi_manager.h"
#include "user/screen_extensions.h"

// Global instance
SignalKClient signalkClient;
SignalKClient* SignalKClient::_instance = nullptr;

// Persistent failure tracking (survives reconnections, reset only on reboot)
static unsigned long _total_health_failures = 0;
static unsigned long _total_disconnect_events = 0;
static unsigned long _total_error_events = 0;
static unsigned long _total_reconnections = 0;
static unsigned long _last_failure_uptime = 0;

// ============================================================================
// InstrumentData
// ============================================================================

void InstrumentData::reset() {
    // Wind
    RESET_BINDING_FIELD(aws_knots, wind_valid);
    awa_degrees = 0.0f;
    tws_knots = 0.0f;
    twd_degrees = 0.0f;
    
    // Navigation
    RESET_BINDING_FIELD(sog_knots, nav_valid);
    RESET_BINDING_FIELD(sog_max_knots, nav_valid);
    RESET_BINDING_FIELD(sog_avg_knots, nav_valid);
    RESET_BINDING_FIELD(cog_degrees, nav_valid);
    RESET_BINDING_FIELD(heading_degrees, nav_valid);
    latitude = 0.0f;
    longitude = 0.0f;
    
    // Depth
    RESET_BINDING_FIELD(depth_meters, depth_valid);
    
    // Electrical
    RESET_BINDING_FIELD(battery_voltage, electrical_valid);
    
    // Date/Time
    strcpy(date_string, "-- --:--:--");
    strcpy(time_string, "--:--");
    datetime_valid = false;
    
    last_update = 0;
}

// ============================================================================
// SignalKClient Constructor/Destructor
// ============================================================================

SignalKClient::SignalKClient()
    : _ws_client(nullptr)
    , _state(SK_DISCONNECTED)
    , _last_connection_attempt(0)
    , _last_data_received(0)
    , _reconnect_delay(SIGNALK_RECONNECT_DELAY_MS)
    , _connection_attempts(0)
    , _data_callback(nullptr)
    , _state_callback(nullptr)
{
    _instance = this;
    _data_mutex = xSemaphoreCreateMutex();
    
    if (_data_mutex == nullptr) {
        Serial.println("[SIGNALK] ERROR: Failed to create mutex!");
    }
}

SignalKClient::~SignalKClient() {
    disconnect();
    if (_data_mutex != nullptr) {
        vSemaphoreDelete(_data_mutex);
    }
    _instance = nullptr;
}

// ============================================================================
// Initialization
// ============================================================================

bool SignalKClient::begin() {
    Serial.println("[SIGNALK] Initializing SignalK client...");
    Serial.printf("[SIGNALK] Server: %s:%d%s\n", SIGNALK_HOST, SIGNALK_PORT, SIGNALK_PATH);
    
    // Auto-subscribe from metadata table
    const SignalKBinding* bindings = signalkBindingGetAll();
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        // Get path from PROGMEM
        String path = String(FPSTR(bindings[i].signalk_path));
        
        // Check if already subscribed
        bool already_subscribed = false;
        for (const String& sub : _subscribed_paths) {
            if (sub == path) {
                already_subscribed = true;
                break;
            }
        }
        if (!already_subscribed) {
            addSubscription(path);
        }
    }
    
    // Keep existing manual subscriptions for backward compatibility
    // (may add duplicates, but that's OK - addSubscription handles it)
#if SIGNALK_ENABLE_WIND_DATA
    subscribeToWindData();
#endif
#if SIGNALK_ENABLE_NAV_DATA
    subscribeToNavigationData();
#endif
#if SIGNALK_ENABLE_DEPTH_DATA
    subscribeToDepthData();
#endif
    subscribeToElectricalData();
    
    Serial.printf("[SIGNALK] %d paths subscribed\n", _subscribed_paths.size());
    return true;
}

// ============================================================================
// Subscription Management
// ============================================================================

void SignalKClient::addSubscription(const String& path) {
    // Check if already subscribed
    for (const auto& p : _subscribed_paths) {
        if (p == path) return;
    }
    _subscribed_paths.push_back(path);
}

void SignalKClient::subscribeToWindData() {
    addSubscription("environment.wind.speedApparent");
    addSubscription("environment.wind.angleApparent");
    addSubscription("environment.wind.speedTrue");
    addSubscription("environment.wind.directionTrue");
}

void SignalKClient::subscribeToNavigationData() {
    addSubscription("navigation.speedOverGround");
    addSubscription("navigation.courseOverGroundTrue");
    addSubscription("navigation.headingTrue");
    addSubscription("navigation.position");
    addSubscription("navigation.datetime");
}

void SignalKClient::subscribeToDepthData() {
    addSubscription("environment.depth.belowKeel");
    addSubscription("environment.depth.belowTransducer");
}

void SignalKClient::subscribeToElectricalData() {
    // Subscribe to wildcard - SignalK servers use different battery IDs
    // (could be "house", "0", "1", a UUID, etc.)
    addSubscription("electrical.batteries.*.voltage");
}

// ============================================================================
// Connection Management
// ============================================================================

bool SignalKClient::connect() {
    if (_state == SK_CONNECTED) return true;
    
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[SIGNALK] Cannot connect - WiFi not available");
        return false;
    }
    
    _setState(SK_CONNECTING, "Connecting...");
    
    // Build WebSocket URL
    String url = "ws://" + String(SIGNALK_HOST) + ":" + String(SIGNALK_PORT) + String(SIGNALK_PATH);
    Serial.printf("[SIGNALK] Connecting to: %s\n", url.c_str());
    
    // Configure WebSocket client with keepalive to detect silent connection failures
    // ROOT CAUSE FIX: Without ping/pong, TCP connections can silently die and ESP32 never knows
    esp_websocket_client_config_t config = {};
    config.uri = url.c_str();
    config.disable_auto_reconnect = true; // We handle reconnection ourselves
    config.pingpong_timeout_sec = 10;     // WebSocket ping/pong heartbeat every 10s - CRITICAL!
    
    // Create client
    _ws_client = esp_websocket_client_init(&config);
    if (_ws_client == nullptr) {
        Serial.println("[SIGNALK] ERROR: Failed to create WebSocket client");
        _setState(SK_ERROR, "Client creation failed");
        return false;
    }
    
    // Register event handler
    esp_websocket_register_events(_ws_client, WEBSOCKET_EVENT_ANY, _staticEventHandler, this);
    
    // Start connection
    esp_err_t err = esp_websocket_client_start(_ws_client);
    if (err != ESP_OK) {
        Serial.printf("[SIGNALK] ERROR: Connection failed: %s\n", esp_err_to_name(err));
        esp_websocket_client_destroy(_ws_client);
        _ws_client = nullptr;
        _setState(SK_ERROR, "Connection start failed");
        return false;
    }
    
    _last_connection_attempt = millis();
    _connection_attempts++;
    
    Serial.println("[SIGNALK] Connection attempt initiated");
    return true;
}

void SignalKClient::disconnect() {
    if (_state != SK_DISCONNECTED && _ws_client != nullptr) {
        Serial.println("[SIGNALK] Disconnecting...");
        
        esp_websocket_client_stop(_ws_client);
        esp_websocket_client_destroy(_ws_client);
        _ws_client = nullptr;
        
        _setState(SK_DISCONNECTED, "Disconnected");
        _connection_attempts = 0;
        _reconnect_delay = SIGNALK_RECONNECT_DELAY_MS;
        
        _invalidateAllData();
    }
}

const char* SignalKClient::getStateString() const {
    switch (_state) {
        case SK_DISCONNECTED: return "DISCONNECTED";
        case SK_CONNECTING: return "CONNECTING";
        case SK_CONNECTED: return "CONNECTED";
        case SK_RECONNECTING: return "RECONNECTING";
        case SK_ERROR: return "ERROR";
        default: return "UNKNOWN";
    }
}

// ============================================================================
// Main Loop
// ============================================================================

void SignalKClient::loop() {
    updateUIOverlay();  // Process deferred UI updates (LVGL thread-safe)
    _handleReconnection();
    _checkDataStaleness();
    _checkConnectionHealth();
}


// ============================================================================
// WebSocket Event Handler (Static)
// ============================================================================

void SignalKClient::_staticEventHandler(void* handler_args, esp_event_base_t base, 
                                        int32_t event_id, void* event_data) {
    SignalKClient* self = static_cast<SignalKClient*>(handler_args);
    if (self) {
        self->_handleWebSocketEvent(event_id, event_data);
    }
}

void SignalKClient::_handleWebSocketEvent(int32_t event_id, void* event_data) {
    switch (event_id) {
        case WEBSOCKET_EVENT_CONNECTED:
            Serial.println("[SIGNALK] WebSocket connected");
            _setState(SK_CONNECTED, "Connected to SignalK server");
            _connection_attempts = 0;
            _reconnect_delay = SIGNALK_RECONNECT_DELAY_MS;
            _last_data_received = millis();  // Reset health check timer
            
            // Send subscriptions after short delay
            delay(100);
            _sendSubscription();
            break;
            
        case WEBSOCKET_EVENT_DISCONNECTED:
            _total_disconnect_events++;
            Serial.printf("[SIGNALK] !!! DISCONNECT EVENT #%lu at uptime %lus !!!\n",
                          _total_disconnect_events, millis() / 1000);
            Serial.printf("[SIGNALK] last_data=%lums ago, heap=%lu\n",
                          millis() - _last_data_received, ESP.getFreeHeap());
            // Update timestamp to prevent immediate reconnect - give WS lib time to cleanup
            _last_connection_attempt = millis();
            // Note: Don't destroy client in callback - let reconnection handler do it
            _setState(SK_RECONNECTING, "Connection lost");
            _invalidateAllData();
            _total_reconnections++;
            Serial.println("[SIGNALK] Disconnect handler complete");
            break;
            
        case WEBSOCKET_EVENT_DATA:
            if (event_data != nullptr) {
                esp_websocket_event_data_t* data = (esp_websocket_event_data_t*)event_data;
                if (data->data_ptr != nullptr && data->data_len > 0) {
                    // Track fragmentation for diagnostics
                    static unsigned long last_frag_log = 0;
                    if (data->payload_offset > 0 || data->payload_len != data->data_len) {
                        unsigned long now = millis();
                        if (now - last_frag_log > 10000) {  // Log at most every 10s
                            Serial.printf("[SIGNALK] Fragmented msg: offset=%d, data_len=%d, payload_len=%d\n",
                                          data->payload_offset, data->data_len, data->payload_len);
                            last_frag_log = now;
                        }
                    }
                    
                    String message((char*)data->data_ptr, data->data_len);
                    _handleMessage(message);
                }
            }
            break;
            
        case WEBSOCKET_EVENT_ERROR:
            _total_error_events++;
            Serial.printf("[SIGNALK] !!! ERROR EVENT #%lu at uptime %lus !!!\n",
                          _total_error_events, millis() / 1000);
            Serial.printf("[SIGNALK] heap=%lu\n", ESP.getFreeHeap());
            // Update timestamp to prevent immediate reconnect
            _last_connection_attempt = millis();
            // Note: Don't destroy client in callback - let reconnection handler do it
            _setState(SK_RECONNECTING, "WebSocket error");
            _invalidateAllData();
            _total_reconnections++;
            Serial.println("[SIGNALK] Error handler complete");
            break;
        
        case WEBSOCKET_EVENT_CLOSED:
            // Event 4: Connection closed cleanly by server or network
            _total_disconnect_events++;
            Serial.printf("[SIGNALK] !!! CLOSED EVENT #%lu at uptime %lus !!!\n",
                          _total_disconnect_events, millis() / 1000);
            Serial.printf("[SIGNALK] last_data=%lums ago, heap=%lu\n",
                          millis() - _last_data_received, ESP.getFreeHeap());
            // Update timestamp to prevent immediate reconnect
            _last_connection_attempt = millis();
            // Note: Don't destroy client in callback - let reconnection handler do it
            _setState(SK_RECONNECTING, "Connection closed");
            _invalidateAllData();
            _total_reconnections++;
            Serial.println("[SIGNALK] Closed handler complete");
            break;
            
        default:
            Serial.printf("[SIGNALK] Unknown WebSocket event: %d\n", event_id);
            break;
    }
}

// ============================================================================
// Message Handling
// ============================================================================

void SignalKClient::_handleMessage(const String& message) {
    // Track message statistics for diagnostics
    static unsigned long msg_count = 0;
    static unsigned long parse_errors = 0;
    static unsigned long last_stats_log = 0;
    
    msg_count++;
    
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, message);
    
    if (error) {
        parse_errors++;
        // Log detailed error info periodically (not every message)
        unsigned long now = millis();
        if (now - last_stats_log > 30000) {  // Every 30 seconds
            Serial.printf("[SIGNALK] Stats: msgs=%lu, errors=%lu (%.1f%%), last_err=%s, msg_len=%d\n",
                          msg_count, parse_errors, 
                          (parse_errors * 100.0f / msg_count),
                          error.c_str(), message.length());
            last_stats_log = now;
        }
        return;
    }
    
    // Handle SignalK delta messages
    if (doc["updates"].is<JsonArray>()) {
        _processDeltaMessage(doc);
    }
}

void SignalKClient::_processDeltaMessage(JsonDocument& doc) {
    JsonArray updates = doc["updates"].as<JsonArray>();
    
    for (JsonObject update : updates) {
        String source = "unknown";
        if (update["source"]["label"].is<const char*>()) {
            source = update["source"]["label"].as<String>();
        }
        
        unsigned long timestamp = millis();
        
        // Update connection health timestamp (essential side-effect from removed _storeValue/_storeStringValue)
        _last_data_received = millis();
        
        JsonArray values = update["values"].as<JsonArray>();
        for (JsonObject value_obj : values) {
            if (!value_obj["path"].is<const char*>()) continue;
            
            String path = value_obj["path"].as<String>();
            JsonVariant value = value_obj["value"];
            
            // Handle different value types
            if (value.is<float>() || value.is<double>() || value.is<int>()) {
                float float_val = value.as<float>();
                
                // Construct SignalKValue and invoke callback (essential side-effect from removed _storeValue)
                SignalKValue sk_value;
                sk_value.path = path;
                sk_value.value = float_val;
                sk_value.string_value = "";
                sk_value.source = source;
                sk_value.timestamp = timestamp;
                sk_value.valid = true;
                sk_value.is_string = false;
                
                if (_data_callback) {
                    _data_callback(path, sk_value);
                }
                
                // Debug: log electrical paths to help identify battery voltage paths
                static unsigned long last_electrical_log = 0;
                if (path.startsWith("electrical.") && millis() - last_electrical_log > 60000) {
                    Serial.printf("[SIGNALK] Electrical path: %s = %.2f\n", path.c_str(), float_val);
                    last_electrical_log = millis();
                }
                
            } else if (value.is<JsonObject>()) {
                // Handle position objects
                JsonObject obj = value.as<JsonObject>();
                if (obj["latitude"].is<float>() && obj["longitude"].is<float>()) {
                    float lat = obj["latitude"].as<float>();
                    float lon = obj["longitude"].as<float>();
                    
                    // Construct SignalKValue for latitude
                    SignalKValue lat_value;
                    lat_value.path = path + ".latitude";
                    lat_value.value = lat;
                    lat_value.string_value = "";
                    lat_value.source = source;
                    lat_value.timestamp = timestamp;
                    lat_value.valid = true;
                    lat_value.is_string = false;
                    
                    if (_data_callback) {
                        _data_callback(lat_value.path, lat_value);
                    }
                    
                    // Construct SignalKValue for longitude
                    SignalKValue lon_value;
                    lon_value.path = path + ".longitude";
                    lon_value.value = lon;
                    lon_value.string_value = "";
                    lon_value.source = source;
                    lon_value.timestamp = timestamp;
                    lon_value.valid = true;
                    lon_value.is_string = false;
                    
                    if (_data_callback) {
                        _data_callback(lon_value.path, lon_value);
                    }
                }
                
            } else if (value.is<const char*>()) {
                String string_val = value.as<String>();
                
                // Construct SignalKValue and invoke callback (essential side-effect from removed _storeStringValue)
                SignalKValue sk_value;
                sk_value.path = path;
                sk_value.value = 0.0f;
                sk_value.string_value = string_val;
                sk_value.source = source;
                sk_value.timestamp = timestamp;
                sk_value.valid = true;
                sk_value.is_string = true;
                
                if (_data_callback) {
                    _data_callback(path, sk_value);
                }
            }
        }
    }
}


// ============================================================================
// Subscription
// ============================================================================

void SignalKClient::_sendSubscription() {
    if (_state != SK_CONNECTED || _subscribed_paths.empty() || _ws_client == nullptr) {
        return;
    }
    
    JsonDocument doc;
    doc["context"] = "vessels.self";
    
    JsonArray subscribe = doc["subscribe"].to<JsonArray>();
    
    for (const String& path : _subscribed_paths) {
        JsonObject sub = subscribe.add<JsonObject>();
        sub["path"] = path;
        sub["period"] = SIGNALK_SUBSCRIPTION_PERIOD_MS;
        sub["minPeriod"] = SIGNALK_MIN_SUBSCRIPTION_PERIOD_MS;
    }
    
    String json;
    serializeJson(doc, json);
    
    esp_websocket_client_send_text(_ws_client, json.c_str(), json.length(), portMAX_DELAY);
    Serial.printf("[SIGNALK] Subscription sent (%d paths)\n", _subscribed_paths.size());
}

// ============================================================================
// Reconnection
// ============================================================================

void SignalKClient::_handleReconnection() {
    if (_state != SK_RECONNECTING) return;
    
    unsigned long now = millis();
    
    // Ensure minimum delay after disconnect before first reconnection attempt
    // This gives the WebSocket library time to clean up internally
    static const unsigned long MIN_RECONNECT_DELAY = 2000;  // 2 seconds minimum
    unsigned long actual_delay = max(_reconnect_delay, MIN_RECONNECT_DELAY);
    
    if (now - _last_connection_attempt >= actual_delay) {
        if (_connection_attempts < SIGNALK_MAX_RECONNECT_ATTEMPTS) {
            // Check WiFi first
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println("[SIGNALK] WiFi not connected, skipping reconnect");
                return;
            }
            
            // After 3 failed attempts, check for zombie WiFi (connected but unreachable)
            if (_connection_attempts >= 3) {
                Serial.println("[SIGNALK] Multiple failures - checking gateway reachability...");
                if (!wifiManager.checkGatewayReachable()) {
                    Serial.println("[SIGNALK] !!! ZOMBIE WIFI DETECTED - gateway unreachable !!!");
                    Serial.println("[SIGNALK] Forcing WiFi reconnection...");
                    wifiManager.forceReconnect();
                    _connection_attempts = 0;  // Reset for fresh start after WiFi reconnects
                    _reconnect_delay = SIGNALK_RECONNECT_DELAY_MS;
                    return;
                }
                Serial.println("[SIGNALK] Gateway reachable - SignalK server may be down");
            }
            
            Serial.printf("[SIGNALK] Reconnection attempt %d/%d (heap=%lu)\n", 
                         _connection_attempts + 1, SIGNALK_MAX_RECONNECT_ATTEMPTS,
                         ESP.getFreeHeap());
            
            // Update timestamp BEFORE cleanup to prevent tight loop on failure
            _last_connection_attempt = now;
            
            // Clean up old connection if not already done
            // NOTE: Both stop() and destroy() can block indefinitely and trigger
            // watchdog timeout when server is unreachable. We just abandon the old
            // client pointer - this leaks memory but prevents crash. Memory leak
            // is acceptable for occasional reconnections.
            if (_ws_client != nullptr) {
                Serial.println("[SIGNALK] Abandoning stale client (avoiding blocking cleanup)");
                Serial.printf("[SIGNALK] Pre-abandon heap=%lu\n", ESP.getFreeHeap());
                _ws_client = nullptr;  // Abandon without destroy - prevents watchdog
            }
            
            // Attempt reconnection
            if (!connect()) {
                Serial.println("[SIGNALK] Connect attempt failed immediately");
            }
            
            // Exponential backoff
            _reconnect_delay = min(_reconnect_delay * 2, (unsigned long)SIGNALK_RECONNECT_MAX_DELAY_MS);
            
        } else {
            Serial.println("[SIGNALK] Max reconnection attempts reached");
            _setState(SK_ERROR, "Max reconnection attempts exceeded");
        }
    }
}

// ============================================================================
// Data Staleness
// ============================================================================

void SignalKClient::_checkDataStaleness() {
    // Data staleness is now handled by instrument_data.cpp via instrumentDataIsValid()
    // This function is kept for API compatibility but no longer performs any operations
    // on the removed _cached_values and _instrument_data structures.
}

void SignalKClient::_invalidateAllData() {
    // Data invalidation is now handled by instrument_data.cpp via instrumentDataInvalidate()
    // which is called from onSignalKStateChange() in main.cpp when disconnection occurs.
    // This function is kept for API compatibility but no longer performs any operations
    // on the removed _cached_values and _instrument_data structures.
}

// ============================================================================
// State Management
// ============================================================================

// Flag for deferred UI update (LVGL not thread-safe, can't update from WS callback)
static volatile bool _ui_update_pending = false;
static volatile SignalKState _ui_pending_state = SK_DISCONNECTED;

void SignalKClient::_setState(SignalKState new_state, const String& message) {
    if (_state != new_state) {
        _state = new_state;
        Serial.printf("[SIGNALK] State: %s - %s\n", getStateString(), message.c_str());
        
        // Defer UI update - LVGL is not thread-safe and we may be in WS callback context
        _ui_pending_state = new_state;
        _ui_update_pending = true;
        
        if (_state_callback) {
            _state_callback(_state, message);
        }
    }
}

void SignalKClient::updateUIOverlay() {
    // Called from main loop to safely update LVGL UI
    if (_ui_update_pending) {
        _ui_update_pending = false;
        switch (_ui_pending_state) {
            case SK_CONNECTED:
                hide_connection_lost_overlay();
                break;
            case SK_RECONNECTING:
                show_connection_lost_overlay("RECONNECTING...");
                break;
            case SK_ERROR:
                show_connection_lost_overlay("CONNECTION ERROR");
                break;
            case SK_DISCONNECTED:
                show_connection_lost_overlay("DISCONNECTED");
                break;
            default:
                break;
        }
    }
}

// ============================================================================
// Connection Health Check
// ============================================================================

void SignalKClient::_checkConnectionHealth() {
    // Only check if we think we're connected
    if (_state != SK_CONNECTED) return;
    
    unsigned long now = millis();
    unsigned long data_age = now - _last_data_received;
    
    // Periodic status every 60 seconds when connected
    static unsigned long last_health_log = 0;
    if (now - last_health_log > 60000) {
        Serial.printf("[SIGNALK] Health: connected, last_data=%lums ago, heap=%lu, fails=%lu/%lu/%lu\n", 
                      data_age, ESP.getFreeHeap(),
                      _total_health_failures, _total_disconnect_events, _total_error_events);
        last_health_log = now;
    }
    
    // If no data received for SIGNALK_CONNECTION_TIMEOUT_MS, connection is dead
    if (_last_data_received > 0 && data_age > SIGNALK_CONNECTION_TIMEOUT_MS) {
        _total_health_failures++;
        _last_failure_uptime = now / 1000;
        
        Serial.printf("[SIGNALK] !!! HEALTH CHECK FAILED #%lu at uptime %lus !!!\n", 
                      _total_health_failures, _last_failure_uptime);
        Serial.printf("[SIGNALK] No data for %lu ms, heap=%lu\n", data_age, ESP.getFreeHeap());
        Serial.printf("[SIGNALK] WebSocket client ptr: %p\n", _ws_client);
        if (_ws_client != nullptr) {
            Serial.printf("[SIGNALK] WebSocket is_connected: %d\n", 
                          esp_websocket_client_is_connected(_ws_client));
        }
        Serial.println("[SIGNALK] Forcing reconnection...");
        
        // Force disconnect and trigger reconnection
        // NOTE: Both stop() and destroy() can block indefinitely and trigger
        // watchdog timeout when server is unreachable. We just abandon the old
        // client pointer - this leaks memory but prevents crash. Memory leak
        // is acceptable for occasional reconnections.
        if (_ws_client != nullptr) {
            Serial.println("[SIGNALK] Abandoning stale client (avoiding blocking cleanup)");
            _ws_client = nullptr;  // Abandon without destroy - prevents watchdog
        }
        
        _setState(SK_RECONNECTING, "Connection timeout - no data received");
        _invalidateAllData();
        _last_data_received = 0;  // Reset to avoid repeated triggers
        _total_reconnections++;
    }
}
