/*
 * SignalK Metadata Bindings
 * 
 * Metadata table defining SignalK path → widget bindings
 * All strings stored in PROGMEM to save RAM
 */

#include "signalk_binding.h"
#include "../include/instrument_data.h"
#include "../include/signalk_client.h"

// Forward declarations for conversion functions
extern float convert_identity(float x);
extern float convert_ms_to_knots(float x);
extern float convert_rad_to_deg(float x);
extern float convert_kelvin_to_celsius(float x);

// Forward declarations for widget getters
extern lv_obj_t* get_widget_ui_aws(void);
extern lv_obj_t* get_widget_ui_sog(void);
extern lv_obj_t* get_widget_ui_depth(void);
extern lv_obj_t* get_widget_ui_cog(void);
extern lv_obj_t* get_widget_ui_heading(void);
extern lv_obj_t* get_widget_ui_status(void);
extern lv_obj_t* get_widget_null(void);

// Forward declaration - we'll access InstrumentData via instrumentDataGet()
// For storage pointers, we need to get a reference to the actual data
// We'll use a helper function in instrument_data.cpp to update values
extern InstrumentData* instrumentDataGetPtr(void);

// Helper function to get pointer to InstrumentData (defined in instrument_data.cpp)
// This allows the metadata system to directly update storage
InstrumentData* instrumentDataGetPtr(void);

// PROGMEM string constants
static const char PROGMEM path_wind_speed_apparent[] = "environment.wind.speedApparent";
static const char PROGMEM path_wind_angle_apparent[] = "environment.wind.angleApparent";
static const char PROGMEM path_wind_speed_true[] = "environment.wind.speedTrue";
static const char PROGMEM path_wind_direction_true[] = "environment.wind.directionTrue";
static const char PROGMEM path_nav_sog[] = "navigation.speedOverGround";
static const char PROGMEM path_nav_cog[] = "navigation.courseOverGroundTrue";
static const char PROGMEM path_nav_heading[] = "navigation.headingTrue";
static const char PROGMEM path_depth_below_keel[] = "environment.depth.belowKeel";
static const char PROGMEM path_depth_below_transducer[] = "environment.depth.belowTransducer";

static const char PROGMEM widget_ui_aws[] = "ui_aws";
static const char PROGMEM widget_ui_sog[] = "ui_sog";
static const char PROGMEM widget_ui_depth[] = "ui_depth";
static const char PROGMEM widget_ui_cog[] = "ui_cog";
static const char PROGMEM widget_ui_heading[] = "ui_heading";
static const char PROGMEM widget_ui_awa[] = "ui_awa";
static const char PROGMEM widget_ui_tws[] = "ui_tws";
static const char PROGMEM widget_ui_twd[] = "ui_twd";

static const char PROGMEM format_float1[] = "%.1f";
static const char PROGMEM format_float0[] = "%.0f";
static const char PROGMEM unit_kts[] = " kts";
static const char PROGMEM unit_deg[] = "°";
static const char PROGMEM unit_m[] = " m";
static const char PROGMEM unit_empty[] = "";

// Metadata table
// Note: Strings are in PROGMEM, but array is in RAM so we can initialize pointers
static SignalKBinding bindings[] = {
    // Wind Data
    {
        path_wind_speed_apparent,
        widget_ui_aws,
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_ms_to_knots,
        format_float1,
        unit_empty,
        false,
        get_widget_ui_aws
    },
    {
        path_wind_angle_apparent,
        widget_ui_awa,  // Note: Currently handled via scale pointer, not label
        nullptr,  // No direct storage (handled separately)
        nullptr,  // Will be set in init
        convert_rad_to_deg,
        format_float0,
        unit_deg,
        true,
        get_widget_null  // AWA uses scale pointer, not label
    },
    {
        path_wind_speed_true,
        widget_ui_tws,
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_ms_to_knots,
        format_float1,
        unit_kts,
        false,
        get_widget_null  // Not displayed yet
    },
    {
        path_wind_direction_true,
        widget_ui_twd,  // Note: Currently handled via scale pointer
        nullptr,
        nullptr,  // Will be set in init
        convert_rad_to_deg,
        format_float0,
        unit_deg,
        true,
        get_widget_null  // TWD uses scale pointer
    },
    
    // Navigation Data
    {
        path_nav_sog,
        widget_ui_sog,
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_ms_to_knots,
        format_float1,
        unit_empty,
        false,
        get_widget_ui_sog
    },
    {
        path_nav_cog,
        widget_ui_cog,
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_rad_to_deg,
        format_float0,
        unit_deg,
        true,
        get_widget_ui_cog
    },
    {
        path_nav_heading,
        widget_ui_heading,
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_rad_to_deg,
        format_float0,
        unit_deg,
        true,
        get_widget_ui_heading
    },
    
    // Depth Data
    {
        path_depth_below_keel,
        widget_ui_depth,
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_identity,  // Already in meters
        format_float1,
        unit_m,
        false,
        get_widget_ui_depth
    },
    {
        path_depth_below_transducer,
        widget_ui_depth,  // Same widget as belowKeel
        nullptr,  // Will be set in init
        nullptr,  // Will be set in init
        convert_identity,
        format_float1,
        unit_m,
        false,
        get_widget_ui_depth
    },
    
    // End marker
    { nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, false, nullptr }
};

// Helper function declaration - implemented in instrument_data.cpp
extern InstrumentData* instrumentDataGetPtr(void);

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
        
        if (strcmp_P(path, path_wind_speed_apparent) == 0) {
            bindings[i].storage_ptr = &data_ptr->aws_knots;
            bindings[i].valid_ptr = &data_ptr->wind_valid;
        }
        else if (strcmp_P(path, path_wind_angle_apparent) == 0) {
            bindings[i].storage_ptr = nullptr;  // Handled separately (scale pointer)
            bindings[i].valid_ptr = &data_ptr->wind_valid;
        }
        else if (strcmp_P(path, path_wind_speed_true) == 0) {
            bindings[i].storage_ptr = &data_ptr->tws_knots;
            bindings[i].valid_ptr = &data_ptr->wind_valid;
        }
        else if (strcmp_P(path, path_wind_direction_true) == 0) {
            bindings[i].storage_ptr = nullptr;  // Handled separately (scale pointer)
            bindings[i].valid_ptr = &data_ptr->wind_valid;
        }
        else if (strcmp_P(path, path_nav_sog) == 0) {
            bindings[i].storage_ptr = &data_ptr->sog_knots;
            bindings[i].valid_ptr = &data_ptr->nav_valid;
        }
        else if (strcmp_P(path, path_nav_cog) == 0) {
            bindings[i].storage_ptr = &data_ptr->cog_degrees;
            bindings[i].valid_ptr = &data_ptr->nav_valid;
        }
        else if (strcmp_P(path, path_nav_heading) == 0) {
            bindings[i].storage_ptr = &data_ptr->heading_degrees;
            bindings[i].valid_ptr = &data_ptr->nav_valid;
        }
        else if (strcmp_P(path, path_depth_below_keel) == 0 || 
                 strcmp_P(path, path_depth_below_transducer) == 0) {
            bindings[i].storage_ptr = &data_ptr->depth_meters;
            bindings[i].valid_ptr = &data_ptr->depth_valid;
        }
    }
    
    Serial.printf("[BINDING] Initialized %d bindings\n", signalkBindingGetCount());
}
