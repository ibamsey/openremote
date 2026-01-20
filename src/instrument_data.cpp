/*
 * TikiRemote Instrument Data Handler Implementation
 * 
 * Converts SignalK data to display units and updates LVGL UI elements
 * Phase 7: Extended Instrument Display
 */

#include "instrument_data.h"
#include "ui/screens.h"
#include "user/screen_extensions.h"
#include <lvgl.h>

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
        // Wind Data
        // ====================================================================
        if (path == "environment.wind.speedApparent") {
            _instrument_data.aws_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.angleApparent") {
            _instrument_data.awa_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.speedTrue") {
            _instrument_data.tws_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.wind_valid = true;
        }
        else if (path == "environment.wind.directionTrue") {
            _instrument_data.twd_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.wind_valid = true;
        }
        
        // ====================================================================
        // Navigation Data
        // ====================================================================
        else if (path == "navigation.speedOverGround") {
            _instrument_data.sog_knots = MarineUnits::msToKnots(value.value);
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.courseOverGroundTrue") {
            _instrument_data.cog_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.headingTrue") {
            _instrument_data.heading_degrees = MarineUnits::normalizeAngle(
                MarineUnits::radToDegrees(value.value)
            );
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.position.latitude") {
            _instrument_data.latitude = value.value;
            _instrument_data.nav_valid = true;
        }
        else if (path == "navigation.position.longitude") {
            _instrument_data.longitude = value.value;
            _instrument_data.nav_valid = true;
        }
        
        // ====================================================================
        // Depth Data
        // ====================================================================
        else if (path == "environment.depth.belowKeel" || 
                 path == "environment.depth.belowTransducer") {
            _instrument_data.depth_meters = value.value;
            _instrument_data.depth_valid = true;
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
        // Phase 7: Update Extended Display (Depth, COG, Heading, Status)
        // ====================================================================
        
        // Depth display
        if (_instrument_data.depth_valid) {
            if (objects.ui_depth != nullptr) {
                char depth_str[8];
                snprintf(depth_str, sizeof(depth_str), "%5.1f", _instrument_data.depth_meters);
                lv_label_set_text(objects.ui_depth, depth_str);
                ui_changed = true;
            }
        }
        
        // COG display
        if (_instrument_data.nav_valid) {
            if (objects.ui_cog != nullptr) {
                char cog_str[8];
                snprintf(cog_str, sizeof(cog_str), "%03.0f°", _instrument_data.cog_degrees);
                lv_label_set_text(objects.ui_cog, cog_str);
                ui_changed = true;
            }
            
            // Heading display
            if (objects.ui_heading != nullptr) {
                char hdg_str[8];
                snprintf(hdg_str, sizeof(hdg_str), "%03.0f°", _instrument_data.heading_degrees);
                lv_label_set_text(objects.ui_heading, hdg_str);
                ui_changed = true;
            }
        }
        
        // Status indicator (data staleness)
        if (objects.ui_status != nullptr) {
            unsigned long age = millis() - _instrument_data.last_update;
            bool any_valid = _instrument_data.wind_valid || _instrument_data.nav_valid || _instrument_data.depth_valid;
            
            if (!any_valid || _instrument_data.last_update == 0) {
                // No data received yet
                lv_label_set_text(objects.ui_status, "NO DATA");
                lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xffcc0000), LV_PART_MAIN | LV_STATE_DEFAULT);
            } else if (age > 30000) {
                // Data is stale (>30 seconds old)
                lv_label_set_text(objects.ui_status, "STALE");
                lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xffcc0000), LV_PART_MAIN | LV_STATE_DEFAULT);
            } else if (age > 10000) {
                // Data is getting old (>10 seconds)
                lv_label_set_text(objects.ui_status, "OLD");
                lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xffcc8800), LV_PART_MAIN | LV_STATE_DEFAULT);
            } else {
                // Data is fresh
                lv_label_set_text(objects.ui_status, "LIVE");
                lv_obj_set_style_text_color(objects.ui_status, lv_color_hex(0xff008800), LV_PART_MAIN | LV_STATE_DEFAULT);
            }
        }
        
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
