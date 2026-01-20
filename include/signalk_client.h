/*
 * TikiRemote SignalK WebSocket Client
 * 
 * Native ESP32 WebSocket client for SignalK marine data
 * Based on: CrowPanel reference implementation
 */

#ifndef SIGNALK_CLIENT_H
#define SIGNALK_CLIENT_H

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <esp_websocket_client.h>
#include <map>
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
struct InstrumentData {
    // Wind data
    float aws_knots;        // Apparent wind speed
    float awa_degrees;      // Apparent wind angle
    float tws_knots;        // True wind speed
    float twd_degrees;      // True wind direction
    bool wind_valid;
    
    // Navigation data
    float sog_knots;        // Speed over ground
    float cog_degrees;      // Course over ground
    float heading_degrees;  // Heading
    float latitude;
    float longitude;
    bool nav_valid;
    
    // Depth data
    float depth_meters;     // Depth below keel/transducer
    bool depth_valid;
    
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
    
    // Data access (thread-safe)
    bool getValue(const String& path, SignalKValue& value);
    float getValueAsFloat(const String& path, float default_value = 0.0f);
    InstrumentData getInstrumentData();
    
    // Callbacks
    void onDataReceived(SignalKDataCallback cb) { _data_callback = cb; }
    void onStateChange(SignalKStateCallback cb) { _state_callback = cb; }

private:
    // ESP32 WebSocket client
    esp_websocket_client_handle_t _ws_client;
    
    // Connection state
    SignalKState _state;
    unsigned long _last_connection_attempt;
    unsigned long _reconnect_delay;
    int _connection_attempts;
    
    // Data management
    std::map<String, SignalKValue> _cached_values;
    std::vector<String> _subscribed_paths;
    InstrumentData _instrument_data;
    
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
    void _storeValue(const String& path, float value, const String& source, unsigned long timestamp);
    void _storeStringValue(const String& path, const String& value, const String& source, unsigned long timestamp);
    void _sendSubscription();
    void _handleReconnection();
    void _checkDataStaleness();
    void _invalidateAllData();
    void _updateInstrumentData(const String& path, float value);
    
    // Static event handler
    static void _staticEventHandler(void* handler_args, esp_event_base_t base, 
                                    int32_t event_id, void* event_data);
    static SignalKClient* _instance;
};

// Marine data conversion utilities
class MarineDataUtils {
public:
    static float msToKnots(float ms) { return ms * 1.94384f; }
    static float knotsToMs(float knots) { return knots / 1.94384f; }
    static float radToDegrees(float rad) { return rad * 180.0f / PI; }
    static float degreesToRad(float deg) { return deg * PI / 180.0f; }
    static float normalizeAngle(float angle);
};

// Global instance
extern SignalKClient signalkClient;

#endif // SIGNALK_CLIENT_H
