/*
 * TikiRemote SignalK Client Implementation
 * 
 * WebSocket client for SignalK marine data server
 */

#include "signalk_client.h"
#include "signalk_binding.h"
#include "signalk_binding_macros.h"

// Global instance
SignalKClient signalkClient;
SignalKClient* SignalKClient::_instance = nullptr;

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
// MarineDataUtils
// ============================================================================

float MarineDataUtils::normalizeAngle(float angle) {
    while (angle < 0) angle += 360.0f;
    while (angle >= 360.0f) angle -= 360.0f;
    return angle;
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
    addSubscription("electrical.batteries.house.voltage");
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
    
    // Configure WebSocket client
    esp_websocket_client_config_t config = {};
    config.uri = url.c_str();
    config.disable_auto_reconnect = true; // We handle reconnection ourselves
    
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
    _handleReconnection();
    _checkDataStaleness();
    _checkConnectionHealth();
}

// ============================================================================
// Data Access (Thread-Safe)
// ============================================================================

bool SignalKClient::getValue(const String& path, SignalKValue& value) {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        auto it = _cached_values.find(path);
        if (it != _cached_values.end() && it->second.valid) {
            value = it->second;
            xSemaphoreGive(_data_mutex);
            return true;
        }
        xSemaphoreGive(_data_mutex);
    }
    return false;
}

float SignalKClient::getValueAsFloat(const String& path, float default_value) {
    SignalKValue value;
    return getValue(path, value) ? value.value : default_value;
}

InstrumentData SignalKClient::getInstrumentData() {
    InstrumentData data;
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        data = _instrument_data;
        xSemaphoreGive(_data_mutex);
    }
    return data;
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
            Serial.println("[SIGNALK] WebSocket disconnected");
            _setState(SK_RECONNECTING, "Connection lost");
            _invalidateAllData();
            break;
            
        case WEBSOCKET_EVENT_DATA:
            if (event_data != nullptr) {
                esp_websocket_event_data_t* data = (esp_websocket_event_data_t*)event_data;
                if (data->data_ptr != nullptr && data->data_len > 0) {
                    String message((char*)data->data_ptr, data->data_len);
                    _handleMessage(message);
                }
            }
            break;
            
        case WEBSOCKET_EVENT_ERROR:
            Serial.println("[SIGNALK] WebSocket error");
            _setState(SK_RECONNECTING, "WebSocket error");
            break;
            
        default:
            break;
    }
}

// ============================================================================
// Message Handling
// ============================================================================

void SignalKClient::_handleMessage(const String& message) {
    JsonDocument doc;
    DeserializationError error = deserializeJson(doc, message);
    
    if (error) {
        // Only log parse errors for non-trivial messages
        if (message.length() > 10) {
            Serial.printf("[SIGNALK] JSON parse error: %s\n", error.c_str());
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
        
        JsonArray values = update["values"].as<JsonArray>();
        for (JsonObject value_obj : values) {
            if (!value_obj["path"].is<const char*>()) continue;
            
            String path = value_obj["path"].as<String>();
            JsonVariant value = value_obj["value"];
            
            // Handle different value types
            if (value.is<float>() || value.is<double>() || value.is<int>()) {
                float float_val = value.as<float>();
                _storeValue(path, float_val, source, timestamp);
                _updateInstrumentData(path, float_val);
                
            } else if (value.is<JsonObject>()) {
                // Handle position objects
                JsonObject obj = value.as<JsonObject>();
                if (obj["latitude"].is<float>() && obj["longitude"].is<float>()) {
                    float lat = obj["latitude"].as<float>();
                    float lon = obj["longitude"].as<float>();
                    _storeValue(path + ".latitude", lat, source, timestamp);
                    _storeValue(path + ".longitude", lon, source, timestamp);
                    _updateInstrumentData(path + ".latitude", lat);
                    _updateInstrumentData(path + ".longitude", lon);
                }
                
            } else if (value.is<const char*>()) {
                String string_val = value.as<String>();
                _storeStringValue(path, string_val, source, timestamp);
            }
        }
    }
}

// ============================================================================
// Data Storage
// ============================================================================

void SignalKClient::_storeValue(const String& path, float value, const String& source, unsigned long timestamp) {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        SignalKValue& cached = _cached_values[path];
        cached.path = path;
        cached.value = value;
        cached.source = source;
        cached.timestamp = timestamp;
        cached.is_string = false;
        cached.valid = true;
        
        // Update last data received timestamp for connection health check
        _last_data_received = millis();
        
        xSemaphoreGive(_data_mutex);
        
        // Notify callback
        if (_data_callback) {
            _data_callback(path, cached);
        }
    }
}

void SignalKClient::_storeStringValue(const String& path, const String& value, const String& source, unsigned long timestamp) {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        SignalKValue& cached = _cached_values[path];
        cached.path = path;
        cached.string_value = value;
        cached.source = source;
        cached.timestamp = timestamp;
        cached.is_string = true;
        cached.valid = true;
        
        xSemaphoreGive(_data_mutex);
        
        // Notify callback
        if (_data_callback) {
            _data_callback(path, cached);
        }
    }
}

void SignalKClient::_updateInstrumentData(const String& path, float value) {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _instrument_data.last_update = millis();
        
        // Wind data
        if (path == "environment.wind.speedApparent") {
            _instrument_data.aws_knots = MarineDataUtils::msToKnots(value);
            _instrument_data.wind_valid = true;
        } else if (path == "environment.wind.angleApparent") {
            _instrument_data.awa_degrees = MarineDataUtils::normalizeAngle(MarineDataUtils::radToDegrees(value));
            _instrument_data.wind_valid = true;
        } else if (path == "environment.wind.speedTrue") {
            _instrument_data.tws_knots = MarineDataUtils::msToKnots(value);
            _instrument_data.wind_valid = true;
        } else if (path == "environment.wind.directionTrue") {
            _instrument_data.twd_degrees = MarineDataUtils::normalizeAngle(MarineDataUtils::radToDegrees(value));
            _instrument_data.wind_valid = true;
        }
        // Navigation data
        else if (path == "navigation.speedOverGround") {
            _instrument_data.sog_knots = MarineDataUtils::msToKnots(value);
            _instrument_data.nav_valid = true;
        } else if (path == "navigation.courseOverGroundTrue") {
            _instrument_data.cog_degrees = MarineDataUtils::normalizeAngle(MarineDataUtils::radToDegrees(value));
            _instrument_data.nav_valid = true;
        } else if (path == "navigation.headingTrue") {
            _instrument_data.heading_degrees = MarineDataUtils::normalizeAngle(MarineDataUtils::radToDegrees(value));
            _instrument_data.nav_valid = true;
        } else if (path == "navigation.position.latitude") {
            _instrument_data.latitude = value;
            _instrument_data.nav_valid = true;
        } else if (path == "navigation.position.longitude") {
            _instrument_data.longitude = value;
            _instrument_data.nav_valid = true;
        }
        // Depth data
        else if (path == "environment.depth.belowKeel" || path == "environment.depth.belowTransducer") {
            _instrument_data.depth_meters = value;
            _instrument_data.depth_valid = true;
        }
        
        xSemaphoreGive(_data_mutex);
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
    
    if (now - _last_connection_attempt >= _reconnect_delay) {
        if (_connection_attempts < SIGNALK_MAX_RECONNECT_ATTEMPTS) {
            // Check WiFi first
            if (WiFi.status() != WL_CONNECTED) {
                Serial.println("[SIGNALK] WiFi not connected, skipping reconnect");
                return;
            }
            
            Serial.printf("[SIGNALK] Reconnection attempt %d/%d\n", 
                         _connection_attempts + 1, SIGNALK_MAX_RECONNECT_ATTEMPTS);
            
            // Clean up old connection
            if (_ws_client != nullptr) {
                esp_websocket_client_stop(_ws_client);
                esp_websocket_client_destroy(_ws_client);
                _ws_client = nullptr;
            }
            delay(200);
            
            // Attempt reconnection
            connect();
            
            // Exponential backoff
            _reconnect_delay = min(_reconnect_delay * 2, (unsigned long)SIGNALK_RECONNECT_MAX_DELAY_MS);
            _last_connection_attempt = now;
            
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
    unsigned long now = millis();
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        for (auto& pair : _cached_values) {
            if (pair.second.valid && (now - pair.second.timestamp) > SIGNALK_DATA_STALE_THRESHOLD_MS) {
                pair.second.valid = false;
            }
        }
        
        // Check instrument data staleness
        if (_instrument_data.last_update > 0 && 
            (now - _instrument_data.last_update) > SIGNALK_DATA_STALE_THRESHOLD_MS) {
            _instrument_data.wind_valid = false;
            _instrument_data.nav_valid = false;
            _instrument_data.depth_valid = false;
            _instrument_data.electrical_valid = false;
        }
        
        xSemaphoreGive(_data_mutex);
    }
}

void SignalKClient::_invalidateAllData() {
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        for (auto& pair : _cached_values) {
            pair.second.valid = false;
        }
        _instrument_data.wind_valid = false;
        _instrument_data.nav_valid = false;
        _instrument_data.depth_valid = false;
        _instrument_data.electrical_valid = false;
        
        xSemaphoreGive(_data_mutex);
    }
}

// ============================================================================
// State Management
// ============================================================================

void SignalKClient::_setState(SignalKState new_state, const String& message) {
    if (_state != new_state) {
        _state = new_state;
        Serial.printf("[SIGNALK] State: %s - %s\n", getStateString(), message.c_str());
        
        if (_state_callback) {
            _state_callback(_state, message);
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
    
    // If no data received for SIGNALK_CONNECTION_TIMEOUT_MS, connection is dead
    if (_last_data_received > 0 && (now - _last_data_received) > SIGNALK_CONNECTION_TIMEOUT_MS) {
        Serial.printf("[SIGNALK] Connection health check FAILED: no data for %lu ms\n", 
                      now - _last_data_received);
        Serial.println("[SIGNALK] Forcing reconnection...");
        
        // Force disconnect and trigger reconnection
        if (_ws_client != nullptr) {
            esp_websocket_client_stop(_ws_client);
            esp_websocket_client_destroy(_ws_client);
            _ws_client = nullptr;
        }
        
        _setState(SK_RECONNECTING, "Connection timeout - no data received");
        _invalidateAllData();
        _last_data_received = 0;  // Reset to avoid repeated triggers
    }
}
