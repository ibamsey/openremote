#include "screen_extensions.h"
#include "../ui/screens.h"
#include "../ui/fonts.h"
#include <stdbool.h>

// Custom UI objects (preserved across EEZ regenerations)
custom_objects_t custom_objects;

// Dynamic storage for wind dial pointers (scale sections)
static lv_scale_section_t *extension_awd_pointer = NULL;
static lv_scale_section_t *extension_twd_pointer = NULL;
static lv_obj_t *connection_status_overlay = NULL;
static bool extensions_initialized = false;

/**
 * @brief Custom screen extension implementation for main screen
 * 
 * This function sets up programmatic UI elements that can't be created in EEZ Studio,
 * such as scale section pointers for the wind indicators.
 * 
 * NOTE: Most widgets should be created in EEZ Studio, not here.
 * 
 * @param main_screen_obj The main screen object (used as parent for any needed elements)
 */
void custom_screen_main_extensions(lv_obj_t *main_screen_obj) {
    if (extensions_initialized) return;  // Only initialize once
    
    // Initialize placeholder
    custom_objects.placeholder = NULL;
    
    // Fix the angle ranges for the dial and awd_indicator
    lv_scale_set_angle_range(objects.dial, 300);
    lv_scale_set_angle_range(objects.awd_indicator, 360);
    
    // Create a style for the apparent wind direction indicator (on dial)
    static lv_style_t awd_style;
    lv_style_init(&awd_style);
    lv_style_set_line_color(&awd_style, lv_color_black());
    lv_style_set_line_width(&awd_style, 10);  // Thick marker

    // Create a style for the true wind direction indicator (on outer ring)
    static lv_style_t twd_style;
    lv_style_init(&twd_style);
    lv_style_set_line_color(&twd_style, lv_color_black());
    lv_style_set_line_width(&twd_style, 6);  // Slightly thinner
   
    // Create AWD pointer section on the dial (inner scale)
    extension_awd_pointer = lv_scale_add_section(objects.dial);
    if (extension_awd_pointer != NULL) {
        lv_scale_section_set_style(extension_awd_pointer, LV_PART_INDICATOR, &awd_style);
        lv_scale_section_set_range(extension_awd_pointer, 0, 5);  // Initial position
    }
    
    // Create TWD pointer section on awd_indicator (outer scale)
    extension_twd_pointer = lv_scale_add_section(objects.awd_indicator);
    if (extension_twd_pointer != NULL) {
        lv_scale_section_set_style(extension_twd_pointer, LV_PART_INDICATOR, &twd_style);
        lv_scale_section_set_range(extension_twd_pointer, 0, 5);  // Initial position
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
        lv_obj_add_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);  // Start hidden
    }
    
    extensions_initialized = true;
}

/**
 * @brief Safely get object dimensions with forced layout update
 */
void get_object_dimensions(lv_obj_t* obj, lv_coord_t* x, lv_coord_t* y, lv_coord_t* width, lv_coord_t* height) {
    if (obj == NULL) return;
    
    // Force immediate layout calculation to get accurate dimensions
    lv_obj_update_layout(obj);
    
    // Get position if requested
    if (x != NULL) *x = lv_obj_get_x(obj);
    if (y != NULL) *y = lv_obj_get_y(obj);
    
    // Get size if requested
    if (width != NULL) *width = lv_obj_get_width(obj);
    if (height != NULL) *height = lv_obj_get_height(obj);
}

/**
 * @brief Get the AWS display widget (placeholder, returns NULL)
 */
lv_obj_t* get_extension_aws_display(void) {
    return NULL;  // No longer used - AWS is now an EEZ widget
}

/**
 * @brief Get the apparent wind angle pointer (scale section)
 */
lv_scale_section_t* get_extension_awd_pointer(void) {
    return extension_awd_pointer;
}

/**
 * @brief Get the true wind direction pointer (scale section)
 */
lv_scale_section_t* get_extension_twd_pointer(void) {
    return extension_twd_pointer;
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
 * @brief Check if connection overlay is currently visible
 */
bool is_connection_overlay_visible(void) {
    if (connection_status_overlay == NULL) return false;
    return !lv_obj_has_flag(connection_status_overlay, LV_OBJ_FLAG_HIDDEN);
}
