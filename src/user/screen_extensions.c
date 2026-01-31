/*
 * Screen Extensions Implementation
 * 
 * Custom UI elements that can't be created in EEZ Studio.
 * These are preserved across EEZ regenerations.
 */

#include "screen_extensions.h"
#include "../ui/screens.h"
#include "../ui/fonts.h"
#include "wind_widget.h"
#include <stdbool.h>

// Custom UI objects (preserved across EEZ regenerations)
custom_objects_t custom_objects;

// Custom wind widget (replaces old EEZ scale-based approach)
static lv_obj_t *wind_widget = NULL;

// Connection status overlay
static lv_obj_t *connection_status_overlay = NULL;

// Voltage scale needle line
static lv_obj_t *volts_needle_line = NULL;

// Initialization guard
static bool extensions_initialized = false;

/**
 * @brief Initialize custom screen extensions for main screen
 * 
 * Creates custom UI elements that can't be made in EEZ Studio.
 * Called once from instrumentDataUpdateUI after screen objects exist.
 * 
 * @param main_screen_obj The main screen object
 */
void custom_screen_main_extensions(lv_obj_t *main_screen_obj) {
    if (extensions_initialized) return;
    
    // Initialize placeholder
    custom_objects.placeholder = NULL;
    custom_objects.volts_needle = NULL;
    
    // Create custom wind widget directly on main screen
    // Positioned at top-left (0, 0), size 272x272
    if (main_screen_obj != NULL) {
        wind_widget = wind_widget_create(main_screen_obj);
        if (wind_widget != NULL) {
            lv_obj_set_pos(wind_widget, 0, 0);
        }
    }
    
    // Create voltage scale needle line
    // The needle is a line object that lv_scale_set_line_needle_value() will position
    if (objects.ui_volts != NULL) {
        volts_needle_line = lv_line_create(objects.ui_volts);
        if (volts_needle_line != NULL) {
            // Style the needle - red line for visibility
            lv_obj_set_style_line_width(volts_needle_line, 3, 0);
            lv_obj_set_style_line_color(volts_needle_line, lv_color_hex(0xFF0000), 0);
            lv_obj_set_style_line_rounded(volts_needle_line, true, 0);
            
            // Store in custom objects
            custom_objects.volts_needle = volts_needle_line;
            
            // Initialize to middle of range (12V)
            lv_scale_set_line_needle_value(objects.ui_volts, volts_needle_line, 20, 12);
        }
    }
    
    // Create connection status overlay (initially hidden)
    connection_status_overlay = lv_label_create(main_screen_obj);
    if (connection_status_overlay != NULL) {
        lv_label_set_text(connection_status_overlay, "CONNECTION LOST");
        lv_obj_set_style_text_color(connection_status_overlay, lv_color_white(), 0);
        lv_obj_set_style_bg_color(connection_status_overlay, lv_color_black(), 0);
        lv_obj_set_style_bg_opa(connection_status_overlay, LV_OPA_80, 0);
        lv_obj_set_style_pad_all(connection_status_overlay, 8, 0);
        lv_obj_set_style_radius(connection_status_overlay, 4, 0);
        lv_obj_center(connection_status_overlay);
        lv_obj_add_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);
    }
    
    extensions_initialized = true;
}

/**
 * @brief Get the custom wind widget
 */
lv_obj_t* get_wind_widget(void) {
    return wind_widget;
}

/**
 * @brief Safely get object dimensions with forced layout update
 */
void get_object_dimensions(lv_obj_t* obj, lv_coord_t* x, lv_coord_t* y, 
                           lv_coord_t* width, lv_coord_t* height) {
    if (obj == NULL) return;
    
    lv_obj_update_layout(obj);
    
    if (x != NULL) *x = lv_obj_get_x(obj);
    if (y != NULL) *y = lv_obj_get_y(obj);
    if (width != NULL) *width = lv_obj_get_width(obj);
    if (height != NULL) *height = lv_obj_get_height(obj);
}

/**
 * @brief Show the connection lost overlay
 */
void show_connection_lost_overlay(const char* message) {
    if (connection_status_overlay != NULL) {
        if (message != NULL) {
            lv_label_set_text(connection_status_overlay, message);
        }
        lv_obj_clear_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);
    }
}

/**
 * @brief Hide the connection lost overlay
 */
void hide_connection_lost_overlay(void) {
    if (connection_status_overlay != NULL) {
        lv_obj_add_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);
    }
}

/**
 * @brief Check if connection overlay is visible
 */
bool is_connection_overlay_visible(void) {
    if (connection_status_overlay == NULL) return false;
    return !lv_obj_has_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);
}

/**
 * @brief Update the voltage scale needle to show a value
 * 
 * Uses lv_scale_set_line_needle_value() to position the needle.
 * The scale range is 10-14V as configured in EEZ Studio.
 */
void update_volts_scale(float voltage) {
    if (volts_needle_line == NULL || objects.ui_volts == NULL) return;
    
    // Clamp voltage to scale range (10-14V)
    if (voltage < 10.0f) voltage = 10.0f;
    if (voltage > 14.0f) voltage = 14.0f;
    
    // Update needle position
    // needle_length of 20 pixels works well for the scale size
    // The value should be in the scale's range (10-14), converted to int32_t
    // Since scale range is integers, we pass voltage directly rounded
    lv_scale_set_line_needle_value(objects.ui_volts, volts_needle_line, 20, (int32_t)(voltage + 0.5f));
}

/**
 * @brief Get the voltage scale needle object
 */
lv_obj_t* get_volts_needle(void) {
    return volts_needle_line;
}
