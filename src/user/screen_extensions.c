/*
 * OpenRemote Screen Extensions Implementation
 * 
 * Custom UI elements that can't be created in EEZ Studio.
 * These are preserved across EEZ regenerations.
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

#include "screen_extensions.h"
#include "../ui/screens.h"
#include "../ui/fonts.h"
#include "wind_widget.h"
#include <stdbool.h>
#include <stdio.h>

// Custom UI objects (preserved across EEZ regenerations)
custom_objects_t custom_objects;

// Custom wind widget (replaces old EEZ scale-based approach)
static lv_obj_t *wind_widget = NULL;

// Connection status overlay
static lv_obj_t *connection_status_overlay = NULL;

// Voltage scale needle line
static lv_obj_t *volts_needle_line = NULL;

// Voltage indicator marker (simple tick mark)
static lv_obj_t *volts_marker = NULL;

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
    
    // Create voltage indicator marker (small triangle/tick mark)
    // The scale is at (754, 252), size 240x40, rotated 270 degrees
    // After rotation: scale runs vertically, 10V at bottom, 14V at top
    // Scale visual range: y from ~252 down to ~252-240 = ~12 (inverted due to rotation)
    if (main_screen_obj != NULL) {
        volts_marker = lv_obj_create(main_screen_obj);
        if (volts_marker != NULL) {
            // Small triangular marker pointing at the scale
            lv_obj_set_size(volts_marker, 8, 12);
            lv_obj_set_style_bg_color(volts_marker, lv_color_black(), 0);
            lv_obj_set_style_bg_opa(volts_marker, LV_OPA_COVER, 0);
            lv_obj_set_style_border_width(volts_marker, 0, 0);
            lv_obj_set_style_radius(volts_marker, 0, 0);
            // Initial position - will be updated by update_volts_scale()
            lv_obj_set_pos(volts_marker, 746, 200);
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
    // Update marker position based on voltage
    // Scale is at (754, 252), size 240x40, rotated 270 degrees
    // The scale runs vertically after rotation
    // 10V at y=252, 14V at y=252-240=12 (scale extends upward)
    // For each volt: 240/4 = 60 pixels
    
    if (volts_marker != NULL) {
        // Clamp voltage to scale range (10-14V)
        float clamped = voltage;
        if (clamped < 10.0f) clamped = 10.0f;
        if (clamped > 14.0f) clamped = 14.0f;
        
        // Calculate Y position
        // At 10V: y = 252 (bottom of scale area)
        // At 14V: y = 252 - 240 = 12 (top of scale area)
        // y = 252 - (voltage - 10) * 60
        int y_pos = 252 - (int)((clamped - 10.0f) * 60.0f);
        
        // Position marker to the left of the scale (scale is at x=754)
        lv_obj_set_pos(volts_marker, 744, y_pos - 6);  // -6 to center marker vertically
    }
}

/**
 * @brief Get the voltage scale needle object
 */
lv_obj_t* get_volts_needle(void) {
    return volts_needle_line;
}
