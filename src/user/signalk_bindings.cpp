/*
 * OpenRemote SignalK Metadata Bindings
 * 
 * Metadata-driven binding system that automatically routes SignalK data to UI widgets.
 * 
 * Features:
 * - Automatic SignalK path subscriptions (no manual subscription calls needed)
 * - Centralized unit conversions via function pointers
 * - PROGMEM string storage to save RAM
 * - Thread-safe data storage with mutex protection
 * 
 * See docs/eez_widget_binding_guide.md for adding new widgets.
 * See docs/adr/002-signalk-metadata-binding.md for design decisions.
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

#include "signalk_binding.h"
#include "../include/instrument_data.h"
#include "../include/signalk_client.h"
#include "../include/user/signalk_conversions.h"
#include "../include/user/widget_getters.h"
#include "signalk_binding_macros.h"

// Forward declaration - we'll access InstrumentData via instrumentDataGet()
// For storage pointers, we need to get a reference to the actual data
// We'll use a helper function in instrument_data.cpp to update values
extern InstrumentData* instrumentDataGetPtr(void);

// PROGMEM string constants
DEFINE_BINDING_PATH(wind_speed_apparent, "environment.wind.speedApparent")
DEFINE_BINDING_PATH(wind_angle_apparent, "environment.wind.angleApparent")
DEFINE_BINDING_PATH(wind_speed_true, "environment.wind.speedTrue")
DEFINE_BINDING_PATH(wind_direction_true, "environment.wind.directionTrue")
DEFINE_BINDING_PATH(nav_sog, "navigation.speedOverGround")
// NOTE: OpenPlotter is currently publishing these as navigation.speedMax / navigation.speedAverage
// (not navigation.speedOverGround.max/avg). Bind to the real observed paths.
DEFINE_BINDING_PATH(nav_sog_max, "navigation.speedMax")
DEFINE_BINDING_PATH(nav_sog_avg, "navigation.speedAverage")
DEFINE_BINDING_PATH(nav_cog, "navigation.courseOverGroundTrue")
DEFINE_BINDING_PATH(nav_heading, "navigation.headingTrue")
DEFINE_BINDING_PATH(depth_below_keel, "environment.depth.belowKeel")
DEFINE_BINDING_PATH(depth_below_transducer, "environment.depth.belowTransducer")

DEFINE_BINDING_WIDGET(ui_aws)
DEFINE_BINDING_WIDGET(ui_sog)
DEFINE_BINDING_WIDGET(ui_sog_max)
DEFINE_BINDING_WIDGET(ui_sog_avg)
DEFINE_BINDING_WIDGET(ui_depth)
DEFINE_BINDING_WIDGET(ui_cog)
DEFINE_BINDING_WIDGET(ui_heading)
DEFINE_BINDING_WIDGET(ui_awa)
DEFINE_BINDING_WIDGET(ui_tws)
DEFINE_BINDING_WIDGET(ui_twd)

static const char PROGMEM format_float1[] = "%.1f";
static const char PROGMEM format_float0[] = "%.0f";
static const char PROGMEM format_deg3[] = "%03.0f";  // 3-digit zero-padded (e.g., "005")
static const char PROGMEM unit_kts[] = " kts";
static const char PROGMEM unit_deg[] = "°";
static const char PROGMEM unit_m[] = " m";
static const char PROGMEM unit_empty[] = "";

// Metadata table
// Note: Strings are in PROGMEM, but array is in RAM so we can initialize pointers
static SignalKBinding bindings[] = {
    // Wind Data (displayed by custom wind widget, not metadata binding)
    BINDING_ENTRY_WITH_GETTER(wind_speed_apparent, ui_aws, convert_ms_to_knots, format_float1, unit_empty, false, get_widget_null),
    BINDING_ENTRY_WITH_GETTER(wind_angle_apparent, ui_awa, convert_rad_to_deg, format_float0, unit_deg, true, get_widget_null),   // scale pointer
    BINDING_ENTRY_WITH_GETTER(wind_speed_true, ui_tws, convert_ms_to_knots, format_float1, unit_kts, false, get_widget_null),      // not displayed yet
    BINDING_ENTRY_WITH_GETTER(wind_direction_true, ui_twd, convert_rad_to_deg, format_float0, unit_deg, true, get_widget_null),    // scale pointer
    
    // Navigation Data
    BINDING_ENTRY(nav_sog, ui_sog, convert_ms_to_knots, format_float1, unit_empty, false),
    BINDING_ENTRY(nav_sog_max, ui_sog_max, convert_ms_to_knots, format_float1, unit_empty, false),
    BINDING_ENTRY(nav_sog_avg, ui_sog_avg, convert_ms_to_knots, format_float1, unit_empty, false),
    BINDING_ENTRY(nav_cog, ui_cog, convert_rad_to_deg, format_deg3, unit_empty, true),
    BINDING_ENTRY(nav_heading, ui_heading, convert_rad_to_deg, format_float0, unit_deg, true),
    
    // Depth Data
    BINDING_ENTRY(depth_below_keel, ui_depth, convert_identity, format_float1, unit_m, false),
    BINDING_ENTRY(depth_below_transducer, ui_depth, convert_identity, format_float1, unit_m, false),
    
    // End marker
    { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false, nullptr }
};

// Implementation functions
const SignalKBinding* signalkBindingGetByPath(const char* path) {
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        // signalk_path is a pointer to PROGMEM string
        if (strcmp_P(path, bindings[i].signalk_path) == 0) {
            return &bindings[i];
        }
    }
    return nullptr;
}

int signalkBindingGetCount(void) {
    int count = 0;
    while (bindings[count].signalk_path != nullptr) count++;
    return count;
}

const SignalKBinding* signalkBindingGetAll(void) {
    return bindings;
}

// Router function - handles incoming SignalK data
// IMPORTANT: This is called from WebSocket callback thread - do NOT update LVGL here!
// Only store data; UI updates happen in signalkBindingUpdateAllWidgets() from main loop.
void signalkBindingHandleData(const String& path, float value) {
    const SignalKBinding* binding = signalkBindingGetByPath(path.c_str());
    
    if (binding == nullptr) {
        return;  // No binding for this path
    }
    
    // Apply conversion
    float converted = binding->converter(value);
    
    // Apply angle normalization if needed
    if (binding->is_angle) {
        converted = MarineUnits::normalizeAngle(converted);
    }
    
    // Store value if storage pointer exists
    // Note: This assumes the caller holds the mutex (instrument_data.cpp does)
    if (binding->storage_ptr != nullptr) {
        *(binding->storage_ptr) = converted;
    }
    
    // Set validity flag
    if (binding->valid_ptr != nullptr) {
        *(binding->valid_ptr) = true;
    }
    
    // DO NOT update widget here - LVGL is not thread-safe!
    // UI updates happen in signalkBindingUpdateAllWidgets() called from main loop
}

void signalkBindingUpdateAllWidgets(void) {
    // Get current data (thread-safe copy)
    InstrumentData data = instrumentDataGet();
    
    // Skip all updates if no data has been received yet
    // This prevents unnecessary work when WiFi/SignalK isn't connected
    if (data.last_update == 0) {
        return;
    }
    
    InstrumentData* original = instrumentDataGetPtr();
    const SignalKBinding* bindings = signalkBindingGetAll();
    
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        const SignalKBinding* binding = &bindings[i];
        
        // Skip if no storage or widget
        if (binding->storage_ptr == nullptr || binding->widget_getter == nullptr) {
            continue;
        }
        
        // Skip if validity flag is false (data not yet received for this binding)
        if (binding->valid_ptr != nullptr && !*(binding->valid_ptr)) {
            continue;
        }
        
        // Get value using pointer offset math (no strcmp_P needed!)
        // Calculate offset from original struct, apply to our thread-safe copy
        ptrdiff_t offset = (char*)binding->storage_ptr - (char*)original;
        float value = *(float*)((char*)&data + offset);
        
        // Get widget
        lv_obj_t* widget = binding->widget_getter();
        if (widget == nullptr) continue;
        
        // Format and update
        char display_str[32];
        snprintf_P(display_str, sizeof(display_str), binding->format_string, value);
        
        if (binding->unit_suffix != nullptr && strlen_P(binding->unit_suffix) > 0) {
            strcat_P(display_str, binding->unit_suffix);
        }
        
        lv_label_set_text(widget, display_str);
    }
}

void signalkBindingInit(void) {
    // Initialize storage pointers
    InstrumentData* data_ptr = instrumentDataGetPtr();
    if (data_ptr == nullptr) {
        Serial.println("[BINDING] ERROR: Failed to get InstrumentData pointer!");
        return;
    }
    
    // Initialize storage and validity pointers for each binding
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        const char* path = bindings[i].signalk_path;
        
        INIT_BINDING_WIRING_IF(wind_speed_apparent, aws_knots, wind_valid)
        INIT_BINDING_WIRING_ELSEIF_NO_STORAGE(wind_angle_apparent, wind_valid)   // scale pointer
        INIT_BINDING_WIRING_ELSEIF(wind_speed_true, tws_knots, wind_valid)
        INIT_BINDING_WIRING_ELSEIF_NO_STORAGE(wind_direction_true, wind_valid)   // scale pointer
        INIT_BINDING_WIRING_ELSEIF(nav_sog, sog_knots, nav_valid)
        INIT_BINDING_WIRING_ELSEIF(nav_sog_max, sog_max_knots, nav_valid)
        INIT_BINDING_WIRING_ELSEIF(nav_sog_avg, sog_avg_knots, nav_valid)
        INIT_BINDING_WIRING_ELSEIF(nav_cog, cog_degrees, nav_valid)
        INIT_BINDING_WIRING_ELSEIF(nav_heading, heading_degrees, nav_valid)
        INIT_BINDING_WIRING_ELSEIF_OR2(depth_below_keel, depth_below_transducer, depth_meters, depth_valid)
    }
    
    Serial.printf("[BINDING] Initialized %d bindings\n", signalkBindingGetCount());
}
