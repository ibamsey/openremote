/*
 * TikiRemote Instrument Data Handler Implementation
 * 
 * Converts SignalK data to display units and updates LVGL UI elements
 * Phase 7: Extended Instrument Display
 */

#include "instrument_data.h"
#include "ui/screens.h"
#include "user/screen_extensions.h"
#include "user/wind_widget.h"
#include "signalk_binding.h"
#include "datetime_utils.h"
#include <lvgl.h>

// Forward declaration - custom_objects is defined in screen_extensions.c
extern custom_objects_t custom_objects;

// ============================================================================
// Static Variables
// ============================================================================

static InstrumentData _instrument_data;
static SemaphoreHandle_t _data_mutex = nullptr;
static bool _extensions_added = false;
static unsigned long _last_ui_update = 0;

// ============================================================================
// Initialization
// ============================================================================

void instrumentDataInit() {
    _data_mutex = xSemaphoreCreateMutex();
    if (_data_mutex == nullptr) {
        Serial.println("[INSTRUMENTS] ERROR: Failed to create mutex!");
        return;
    }
    
    _instrument_data.reset();
    _extensions_added = false;
    _last_ui_update = 0;
    
    // Initialize metadata binding system
    signalkBindingInit();
    
    Serial.println("[INSTRUMENTS] Initialized");
}

// ============================================================================
// SignalK Data Handler
// ============================================================================

void instrumentDataHandleSignalK(const String& path, const SignalKValue& value) {
    if (_data_mutex == nullptr) return;
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _instrument_data.last_update = millis();
        
        // ====================================================================
        // Wind Data - Must update InstrumentData for wind widget pointer
        // These are processed BEFORE metadata binding so the widget can access them
        // ====================================================================
        if (path == "environment.wind.angleApparent") {
            _instrument_data.awa_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.directionTrue") {
            _instrument_data.twd_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.wind_valid = true;
        }
        
        // Try metadata-driven binding for widget updates
        const SignalKBinding* binding = signalkBindingGetByPath(path.c_str());
        if (binding != nullptr) {
            // Use metadata system
            signalkBindingHandleData(path, value.value);
            xSemaphoreGive(_data_mutex);
            return;
        }
        
        // ====================================================================
        // Navigation Data - Special cases
        // ====================================================================
        else if (path == "navigation.position.latitude") {
            _instrument_data.latitude = value.value;
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.position.longitude") {
            _instrument_data.longitude = value.value;
            _instrument_data.nav_valid = true;
        }
        
        // ====================================================================
        // Electrical Data - Battery voltage
        // Handle any battery voltage path (house, 0, 1, uuid, etc.)
        // ====================================================================
        else if (path.startsWith("electrical.batteries.") && path.endsWith(".voltage")) {
            _instrument_data.battery_voltage = value.value;
            _instrument_data.electrical_valid = true;
            Serial.printf("[INSTRUMENTS] Battery: %.2fV (electrical_valid=true)\n", value.value);
        }
        
        xSemaphoreGive(_data_mutex);
    }
}

// Handle datetime string (called from SignalK string value callback)
void instrumentDataHandleDateTime(const String& utc_datetime_string) {
    if (_data_mutex == nullptr) return;
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _instrument_data.last_update = millis();
        
        // Parse UTC timestamp and format as BST time and date
        if (parseAndFormatUTC(utc_datetime_string, 
                              _instrument_data.time_string, sizeof(_instrument_data.time_string),
                              _instrument_data.date_string, sizeof(_instrument_data.date_string))) {
            _instrument_data.datetime_valid = true;
        } else {
            // Invalid timestamp
            strcpy(_instrument_data.time_string, "--:--");
            strcpy(_instrument_data.date_string, "-- --:--:--");
            _instrument_data.datetime_valid = false;
        }
        
        xSemaphoreGive(_data_mutex);
    }
}

// ============================================================================
// UI Update
// ============================================================================

void instrumentDataUpdateUI() {
    if (_data_mutex == nullptr) return;
    
    // Add screen extensions once (after first layout when objects exist)
    if (!_extensions_added && objects.main != nullptr) {
        Serial.println("[INSTRUMENTS] Adding screen extensions...");
        custom_screen_main_extensions(objects.main);
        _extensions_added = true;
        Serial.println("[INSTRUMENTS] Screen extensions added");
    }
    
    // Update widgets via optimized metadata system
    // Uses pointer offset math instead of strcmp_P - much faster
    signalkBindingUpdateAllWidgets();
    
    // Update date/time widgets (handled separately as strings)
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (_instrument_data.datetime_valid) {
            extern lv_obj_t* get_widget_ui_time(void);
            extern lv_obj_t* get_widget_ui_date(void);
            
            lv_obj_t* time_widget = get_widget_ui_time();
            lv_obj_t* date_widget = get_widget_ui_date();
            
            if (time_widget != nullptr) {
                lv_label_set_text(time_widget, _instrument_data.time_string);
            }
            if (date_widget != nullptr) {
                lv_label_set_text(date_widget, _instrument_data.date_string);
            }
        }
        xSemaphoreGive(_data_mutex);
    }
    
    // Update voltage scale with battery voltage
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (_instrument_data.electrical_valid) {
            static unsigned long last_volts_log = 0;
            if (millis() - last_volts_log > 5000) {
                Serial.printf("[INSTRUMENTS] Updating volts scale: %.2fV\n", _instrument_data.battery_voltage);
                last_volts_log = millis();
            }
            update_volts_scale(_instrument_data.battery_voltage);
        }
        xSemaphoreGive(_data_mutex);
    }
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        const int16_t marker_size = 2;  // Width of wind direction marker on scale
        bool ui_changed = false;
        
        // ====================================================================
        // Update Wind Display (using new custom wind widget)
        // ====================================================================
        if (_instrument_data.wind_valid) {
            lv_obj_t* wind_widget = get_wind_widget();
            
            if (wind_widget != nullptr) {
                // Update wind widget with current data
                wind_widget_set_awa(wind_widget, _instrument_data.awa_degrees);
                wind_widget_set_twd(wind_widget, _instrument_data.twd_degrees);
                wind_widget_set_aws(wind_widget, _instrument_data.aws_knots);
                wind_widget_set_tws(wind_widget, _instrument_data.tws_knots);
                ui_changed = true;
            }
        }
        
        // ====================================================================
        // Update Navigation Display (SOG)
        // ====================================================================
        if (_instrument_data.nav_valid) {
            if (objects.ui_sog != nullptr) {
                char sog_str[8];
                snprintf(sog_str, sizeof(sog_str), "%4.1f", _instrument_data.sog_knots);
                lv_label_set_text(objects.ui_sog, sog_str);
                ui_changed = true;
            }
        }
        
        // ====================================================================
        // Extended Display (Depth, COG, Heading)
        // ====================================================================
        // NOTE: These are now handled by the metadata binding system
        // (signalkBindingUpdateAllWidgets) when EEZ widgets are created.
        // Add widgets in EEZ Studio and update widget_getters.cpp to bind them.
        
        xSemaphoreGive(_data_mutex);
        
        // Log periodically (every 5 seconds)
        unsigned long now = millis();
        if (ui_changed && now - _last_ui_update > 5000) {
            _last_ui_update = now;
            Serial.printf("[INSTRUMENTS] AWS: %.1f kt, AWA: %.0f°, SOG: %.1f kt, COG: %.0f°, HDG: %.0f°, Depth: %.1f m\n",
                _instrument_data.aws_knots, 
                _instrument_data.awa_degrees,
                _instrument_data.sog_knots,
                _instrument_data.cog_degrees,
                _instrument_data.heading_degrees,
                _instrument_data.depth_meters);
        }
    }
}

// ============================================================================
// Data Access
// ============================================================================

InstrumentData instrumentDataGet() {
    InstrumentData copy;
    if (_data_mutex != nullptr && xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        copy = _instrument_data;
        xSemaphoreGive(_data_mutex);
    }
    return copy;
}

bool instrumentDataIsValid(unsigned long stale_threshold_ms) {
    bool valid = false;
    if (_data_mutex != nullptr && xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        unsigned long age = millis() - _instrument_data.last_update;
        valid = (_instrument_data.wind_valid || _instrument_data.nav_valid || _instrument_data.depth_valid)
                && age < stale_threshold_ms;
        xSemaphoreGive(_data_mutex);
    }
    return valid;
}

void instrumentDataInvalidate() {
    if (_data_mutex != nullptr && xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        _instrument_data.wind_valid = false;
        _instrument_data.nav_valid = false;
        _instrument_data.depth_valid = false;
        xSemaphoreGive(_data_mutex);
        Serial.println("[INSTRUMENTS] Data invalidated");
    }
}

InstrumentData* instrumentDataGetPtr(void) {
    // Return pointer to internal data
    // WARNING: Caller must ensure mutex is held when accessing!
    return &_instrument_data;
}
