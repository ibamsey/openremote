/*
 * TikiRemote Instrument Data Handler Implementation
 * 
 * Converts SignalK data to display units and updates LVGL UI elements
 * Phase 7: Extended Instrument Display
 */

#include "instrument_data.h"
#include "ui/screens.h"
#include "user/screen_extensions.h"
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
        
        // Try metadata-driven binding first
        const SignalKBinding* binding = signalkBindingGetByPath(path.c_str());
        if (binding != nullptr) {
            // Use metadata system
            signalkBindingHandleData(path, value.value);
            xSemaphoreGive(_data_mutex);
            return;
        }
        
        // Fallback to existing if/else for special cases (AWA/TWD scale pointers)
        // and paths not yet in metadata table
        
        // ====================================================================
        // Wind Data - Special cases (scale pointers)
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
    
    // TODO: Update voltage gauge - need proper LVGL scale needle implementation
    
    if (xSemaphoreTake(_data_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        const int16_t marker_size = 2;  // Width of wind direction marker on scale
        bool ui_changed = false;
        
        // ====================================================================
        // Update Wind Display
        // ====================================================================
        if (_instrument_data.wind_valid) {
            // Apparent wind speed label (center of dial)
            if (objects.ui_aws != nullptr) {
                char aws_str[8];
                snprintf(aws_str, sizeof(aws_str), "%5.1f", _instrument_data.aws_knots);
                lv_label_set_text(objects.ui_aws, aws_str);
                ui_changed = true;
            }
            
            // Apparent wind angle pointer (on dial scale)
            lv_scale_section_t* awd_ptr = get_extension_awd_pointer();
            if (awd_ptr != nullptr && objects.dial != nullptr) {
                int32_t awd_d = (int32_t)_instrument_data.awa_degrees;
                lv_scale_section_set_range(awd_ptr, awd_d - marker_size, awd_d + marker_size);
                lv_obj_invalidate(objects.dial);
                ui_changed = true;
            }
            
            // True wind direction pointer (on outer awd_indicator scale)
            lv_scale_section_t* twd_ptr = get_extension_twd_pointer();
            if (twd_ptr != nullptr && objects.awd_indicator != nullptr) {
                int32_t twd_d = (int32_t)_instrument_data.twd_degrees;
                lv_scale_section_set_range(twd_ptr, twd_d - marker_size, twd_d + marker_size);
                lv_obj_invalidate(objects.awd_indicator);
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
