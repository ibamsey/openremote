/*
 * Wind Widget Implementation
 * 
 * Custom LVGL widget for displaying wind direction and speed on a marine display.
 * 
 * COORDINATE SYSTEM OVERVIEW
 * ==========================
 * 
 * This widget uses a marine-oriented coordinate system where:
 *   - 0° = bow (top of display, 12 o'clock)
 *   - Angles increase clockwise (starboard = positive)
 *   - Scale shows 30° to 330° (300° arc, excluding 60° no-go zone at bow)
 * 
 * LVGL's native coordinate system is different:
 *   - 0° = right (3 o'clock)
 *   - Math functions (sin/cos) use counter-clockwise positive direction
 *   - Y-axis increases downward
 * 
 * The conversion formula used throughout: lvgl_angle = (180 - our_angle)
 *   - 0° our (top)   → 180° LVGL (left)   → renders at top due to Y-flip
 *   - 90° our (right) → 90° LVGL (top)    → renders at right due to Y-flip
 *   - 180° our (bottom) → 0° LVGL (right) → renders at bottom
 * 
 * DUAL ARC DESIGN
 * ===============
 * 
 * The gauge has two concentric arcs:
 *   - Outer arc: at WIND_WIDGET_DIAL_RADIUS (130px)
 *   - Inner arc: at WIND_WIDGET_DIAL_RADIUS - ARC_GAP (120px)
 * 
 * The wind direction pointer is a triangle sitting between the arcs,
 * with its tip pointing toward the center.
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

#include "wind_widget.h"
#include "../ui/fonts.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

/* ============================================================================
 * CONSTANTS
 * ============================================================================ */

// Dual arc configuration
#define ARC_GAP           10   // Gap between outer and inner arcs
#define OUTER_RADIUS      WIND_WIDGET_DIAL_RADIUS
#define INNER_RADIUS      (WIND_WIDGET_DIAL_RADIUS - ARC_GAP)

// Label dimensions (used for positioning and pivot calculations)
#define LABEL_WIDTH  30
#define LABEL_HEIGHT 16

// Tick mark sizes (from outer arc inward)
#define TICK_MAJOR_LENGTH 15
#define TICK_MINOR_LENGTH 10
#define TICK_MAJOR_WIDTH  3
#define TICK_MINOR_WIDTH  2

// Triangle pointer dimensions (AWA - larger, filled)
#define TRIANGLE_WIDTH    24   // Width of AWA triangle base (doubled for visibility)

// TWD triangle (smaller, white fill with black border)
#define TWD_TRIANGLE_WIDTH 13  // Width for TWD indicator

// Arc properties
#define ARC_WIDTH 2

/* ============================================================================
 * INTERNAL DATA STRUCTURE
 * ============================================================================ */

typedef struct {
    float awa_degrees;           // Apparent wind angle (0-360)
    float twd_degrees;           // True wind direction (0-360)
    float aws_knots;             // Apparent wind speed
    float tws_knots;             // True wind speed
    bool show_tws;               // Display mode: false=AWS, true=TWS
    lv_obj_t *speed_label;       // Center speed display
    lv_obj_t *mode_label;        // Mode indicator ([AWS]/[TWS])
    lv_obj_t *angle_labels[11];  // Scale labels (30°, 60°, ..., 330°)
} wind_widget_data_t;

/* ============================================================================
 * FORWARD DECLARATIONS
 * ============================================================================ */

static void wind_widget_draw_event_cb(lv_event_t *e);
static void wind_widget_click_event_cb(lv_event_t *e);
static void update_speed_display(lv_obj_t *widget);
static void draw_tick_mark(lv_layer_t *layer, lv_point_t *center, int16_t radius,
                           int16_t angle, bool is_major);
static void draw_wind_triangle(lv_layer_t *layer, lv_point_t *center,
                               int16_t outer_radius, int16_t inner_radius,
                               float angle_degrees, int16_t triangle_width, 
                               bool filled, lv_color_t fill_color);
static void draw_boat_icon(lv_layer_t *layer, lv_point_t *center, int16_t y_offset);

/* ============================================================================
 * HELPER FUNCTIONS
 * ============================================================================ */

/**
 * Convert degrees to radians
 */
static float deg_to_rad(float deg) {
    return deg * M_PI / 180.0f;
}

/**
 * Normalize angle to 0-360 range
 */
static float normalize_angle(float angle) {
    while (angle < 0.0f) angle += 360.0f;
    while (angle >= 360.0f) angle -= 360.0f;
    return angle;
}

/**
 * Convert our angle system to LVGL angle system
 * Our: 0° = top (bow), clockwise positive
 * LVGL: 0° = right, with Y-axis flipped
 * Formula: lvgl_angle = (180 - our_angle)
 */
static int16_t our_angle_to_lvgl(float our_angle) {
    int16_t lvgl_angle = (int16_t)(180.0f - our_angle);
    while (lvgl_angle < 0) lvgl_angle += 360;
    while (lvgl_angle >= 360) lvgl_angle -= 360;
    return lvgl_angle;
}

/* ============================================================================
 * WIDGET CREATION
 * ============================================================================ */

lv_obj_t* wind_widget_create(lv_obj_t *parent) {
    // Create base object
    lv_obj_t *widget = lv_obj_create(parent);
    if (widget == NULL) return NULL;
    
    // Configure widget size and styling
    lv_obj_set_size(widget, WIND_WIDGET_SIZE, WIND_WIDGET_SIZE);
    lv_obj_set_style_bg_opa(widget, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(widget, 0, 0);
    lv_obj_set_style_pad_all(widget, 0, 0);
    
    // Allocate and initialize widget data
    wind_widget_data_t *data = (wind_widget_data_t*)lv_malloc(sizeof(wind_widget_data_t));
    if (data == NULL) {
        lv_obj_delete(widget);
        return NULL;
    }
    memset(data, 0, sizeof(wind_widget_data_t));
    lv_obj_set_user_data(widget, data);
    
    // Register event callbacks
    lv_obj_add_event_cb(widget, wind_widget_draw_event_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(widget, wind_widget_click_event_cb, LV_EVENT_CLICKED, NULL);
    
    // Create center speed display (rotated -90° to read correctly)
    data->speed_label = lv_label_create(widget);
    if (data->speed_label != NULL) {
        lv_obj_set_size(data->speed_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(data->speed_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(data->speed_label, &ui_font_oswald85_semi_bold, 0);
        lv_label_set_text(data->speed_label, "00.0");
        // Center the label
        lv_obj_center(data->speed_label);
        // Rotate -90° (anticlockwise) - set pivot at center
        lv_obj_set_style_transform_pivot_x(data->speed_label, LV_PCT(50), 0);
        lv_obj_set_style_transform_pivot_y(data->speed_label, LV_PCT(50), 0);
        lv_obj_set_style_transform_rotation(data->speed_label, -900, 0);  // -90° in 0.1° units
    }
    
    // Create mode indicator label (positioned for rotated layout)
    data->mode_label = lv_label_create(widget);
    if (data->mode_label != NULL) {
        lv_obj_set_size(data->mode_label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_text_align(data->mode_label, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(data->mode_label, &ui_font_oswald_semi_bold36, 0);
        lv_label_set_text(data->mode_label, "AWS");
        // Position to the right of rotated speed label (which reads vertically)
        // Increased offset for larger font
        lv_obj_align(data->mode_label, LV_ALIGN_CENTER, 65, 0);
        // Rotate to match speed label
        lv_obj_set_style_transform_pivot_x(data->mode_label, LV_PCT(50), 0);
        lv_obj_set_style_transform_pivot_y(data->mode_label, LV_PCT(50), 0);
        lv_obj_set_style_transform_rotation(data->mode_label, -900, 0);
    }
    
    // Create scale labels (30°, 60°, 90°, ..., 330°)
    // Labels are positioned inside the inner dial
    lv_point_t widget_center = {
        .x = WIND_WIDGET_SIZE / 2,
        .y = WIND_WIDGET_SIZE / 2
    };
    // Labels positioned inside the inner arc
    int16_t label_radius = INNER_RADIUS - 20;
    
    for (int i = 0; i < 11; i++) {
        int angle = 30 + (i * 30);  // 30, 60, 90, ..., 330
        
        // Convert to LVGL angle and calculate position
        int16_t lvgl_angle = our_angle_to_lvgl(angle);
        float angle_rad = deg_to_rad(lvgl_angle);
        
        // Calculate label center position (widget-relative coordinates)
        int16_t label_x = widget_center.x + (int16_t)(cosf(angle_rad) * label_radius);
        int16_t label_y = widget_center.y - (int16_t)(sinf(angle_rad) * label_radius);
        
        // Create and configure label
        lv_obj_t *label = lv_label_create(widget);
        if (label != NULL) {
            char label_text[8];
            snprintf(label_text, sizeof(label_text), "%d", angle);
            lv_label_set_text(label, label_text);
            
            // Text alignment based on angle position:
            // > 180 (port side): left justify
            // < 180 (starboard side): right justify  
            // = 180 (bottom): center justify
            lv_text_align_t align;
            if (angle > 180) {
                align = LV_TEXT_ALIGN_LEFT;
            } else if (angle < 180) {
                align = LV_TEXT_ALIGN_RIGHT;
            } else {
                align = LV_TEXT_ALIGN_CENTER;
            }
            
            // Style: justified text, no padding/border
            lv_obj_set_style_text_align(label, align, 0);
            lv_obj_set_style_text_font(label, &ui_font_oswald_semi_bold14, 0);
            lv_obj_set_size(label, LABEL_WIDTH, LABEL_HEIGHT);
            lv_obj_set_style_pad_all(label, 0, 0);
            lv_obj_set_style_border_width(label, 0, 0);
            
            // Position: offset by half label size to center on calculated point
            lv_obj_set_pos(label, label_x - LABEL_WIDTH/2, label_y - LABEL_HEIGHT/2);
            
            // Rotation: -90° to make labels upright (horizontal text)
            // CRITICAL: Set explicit pivot at label center (LVGL 9 requirement)
            lv_obj_set_style_transform_pivot_x(label, LABEL_WIDTH/2, 0);
            lv_obj_set_style_transform_pivot_y(label, LABEL_HEIGHT/2, 0);
            lv_obj_set_style_transform_rotation(label, -900, 0);  // -90° (LVGL uses 0.1° units)
            
            data->angle_labels[i] = label;
        }
    }
    
    // Initialize display
    update_speed_display(widget);
    
    return widget;
}

/* ============================================================================
 * DRAWING FUNCTIONS
 * ============================================================================ */

/**
 * Main draw event callback - renders arcs, ticks, and pointer
 */
static void wind_widget_draw_event_cb(lv_event_t *e) {
    lv_obj_t *widget = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    
    if (data == NULL) return;
    
    // Calculate widget center (widget-relative)
    lv_point_t center = {
        .x = WIND_WIDGET_SIZE / 2,
        .y = WIND_WIDGET_SIZE / 2
    };
    
    // Calculate arc center in screen coordinates
    lv_point_t arc_center;
    lv_obj_t *parent = lv_obj_get_parent(widget);
    if (parent != NULL) {
        lv_area_t parent_coords;
        lv_obj_get_coords(parent, &parent_coords);
        arc_center.x = parent_coords.x1 + lv_obj_get_x(widget) + center.x;
        arc_center.y = parent_coords.y1 + lv_obj_get_y(widget) + center.y;
    } else {
        lv_area_t coords;
        lv_obj_get_coords(widget, &coords);
        arc_center.x = coords.x1 + center.x;
        arc_center.y = coords.y1 + center.y;
    }
    
    // Arc angles: Our 30° = LVGL 150°, our 330° = LVGL 210°
    // LVGL draws counter-clockwise, so start=210°, end=150° draws 300°
    
    // Draw OUTER arc (at original radius)
    lv_draw_arc_dsc_t arc_dsc;
    lv_draw_arc_dsc_init(&arc_dsc);
    arc_dsc.base.layer = layer;
    arc_dsc.color = lv_color_black();
    arc_dsc.width = ARC_WIDTH;
    arc_dsc.rounded = 1;
    arc_dsc.center = arc_center;
    arc_dsc.radius = OUTER_RADIUS;
    arc_dsc.start_angle = 210;  // Our 330°
    arc_dsc.end_angle = 150;    // Our 30°
    lv_draw_arc(layer, &arc_dsc);
    
    // Draw INNER arc (reduced by ARC_GAP)
    arc_dsc.radius = INNER_RADIUS;
    lv_draw_arc(layer, &arc_dsc);
    
    // Draw tick marks at 30° intervals (on inner arc)
    for (int angle = WIND_WIDGET_SCALE_START; angle <= WIND_WIDGET_SCALE_END; angle += 30) {
        bool is_major = (angle % 90 == 0);
        draw_tick_mark(layer, &arc_center, INNER_RADIUS, angle, is_major);
    }
    
    // Draw AWA triangle first (larger, black filled, extends over inner arc)
    draw_wind_triangle(layer, &arc_center, OUTER_RADIUS, INNER_RADIUS,
                       data->awa_degrees, TRIANGLE_WIDTH, true, lv_color_black());
    
    // Draw TWD triangle on top (smaller, white fill with black border)
    draw_wind_triangle(layer, &arc_center, OUTER_RADIUS, INNER_RADIUS, 
                       data->twd_degrees, TWD_TRIANGLE_WIDTH, true, lv_color_white());
    // Add black border to TWD triangle
    draw_wind_triangle(layer, &arc_center, OUTER_RADIUS, INNER_RADIUS, 
                       data->twd_degrees, TWD_TRIANGLE_WIDTH, false, lv_color_black());
    
    // Draw extension lines at 30° and 330° (no-go zone boundary markers)
    // Start 40px in from inner arc, extend 50px toward center
    {
        lv_draw_line_dsc_t line_dsc;
        lv_draw_line_dsc_init(&line_dsc);
        line_dsc.base.layer = layer;
        line_dsc.color = lv_color_black();
        line_dsc.width = 2;
        line_dsc.opa = LV_OPA_COVER;
        
        int16_t start_radius = INNER_RADIUS - 30;
        int16_t end_radius = start_radius - 40;
        
        // 30° line (starboard no-go boundary)
        int16_t angle_30 = our_angle_to_lvgl(30);
        float rad_30 = deg_to_rad(angle_30);
        line_dsc.p1.x = arc_center.x + (int16_t)(cosf(rad_30) * start_radius);
        line_dsc.p1.y = arc_center.y - (int16_t)(sinf(rad_30) * start_radius);
        line_dsc.p2.x = arc_center.x + (int16_t)(cosf(rad_30) * end_radius);
        line_dsc.p2.y = arc_center.y - (int16_t)(sinf(rad_30) * end_radius);
        lv_draw_line(layer, &line_dsc);
        
        // 330° line (port no-go boundary)
        int16_t angle_330 = our_angle_to_lvgl(330);
        float rad_330 = deg_to_rad(angle_330);
        line_dsc.p1.x = arc_center.x + (int16_t)(cosf(rad_330) * start_radius);
        line_dsc.p1.y = arc_center.y - (int16_t)(sinf(rad_330) * start_radius);
        line_dsc.p2.x = arc_center.x + (int16_t)(cosf(rad_330) * end_radius);
        line_dsc.p2.y = arc_center.y - (int16_t)(sinf(rad_330) * end_radius);
        lv_draw_line(layer, &line_dsc);
    }
    
    // Draw boat icon above center (above AWS display)
    // x_offset is negative = toward bow = "up" in rotated display
    draw_boat_icon(layer, &arc_center, -91);
}

/**
 * Draw a tick mark at the specified angle (from outer arc inward)
 */
static void draw_tick_mark(lv_layer_t *layer, lv_point_t *center, int16_t radius,
                           int16_t angle, bool is_major) {
    int16_t lvgl_angle = our_angle_to_lvgl(angle);
    float angle_rad = deg_to_rad(lvgl_angle);
    
    int16_t tick_length = is_major ? TICK_MAJOR_LENGTH : TICK_MINOR_LENGTH;
    // Ticks start at outer arc and extend inward
    int16_t outer_radius = OUTER_RADIUS;
    int16_t inner_radius = OUTER_RADIUS - tick_length;
    
    // Calculate tick endpoints
    lv_point_t start = {
        .x = center->x + (int16_t)(cosf(angle_rad) * outer_radius),
        .y = center->y - (int16_t)(sinf(angle_rad) * outer_radius)
    };
    lv_point_t end = {
        .x = center->x + (int16_t)(cosf(angle_rad) * inner_radius),
        .y = center->y - (int16_t)(sinf(angle_rad) * inner_radius)
    };
    
    // Draw tick line
    lv_draw_line_dsc_t line_dsc;
    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.base.layer = layer;
    line_dsc.color = lv_color_black();
    line_dsc.width = is_major ? TICK_MAJOR_WIDTH : TICK_MINOR_WIDTH;
    line_dsc.opa = LV_OPA_COVER;
    line_dsc.p1.x = start.x;
    line_dsc.p1.y = start.y;
    line_dsc.p2.x = end.x;
    line_dsc.p2.y = end.y;
    lv_draw_line(layer, &line_dsc);
}

/**
 * Draw a wind direction triangle between the arcs
 * Triangle points toward center, base is on outer arc
 * 
 * @param layer Drawing layer
 * @param center Center point of the gauge
 * @param outer_radius Outer arc radius
 * @param inner_radius Inner arc radius
 * @param angle_degrees Wind angle in degrees (0-360)
 * @param triangle_width Width of the triangle base in pixels
 * @param filled If true, draw filled triangle; if false, draw outline only
 * @param fill_color Color for fill (or outline if not filled)
 */
static void draw_wind_triangle(lv_layer_t *layer, lv_point_t *center,
                               int16_t outer_radius, int16_t inner_radius,
                               float angle_degrees, int16_t triangle_width, 
                               bool filled, lv_color_t fill_color) {
    float angle = normalize_angle(angle_degrees);
    int16_t lvgl_angle = our_angle_to_lvgl(angle);
    float angle_rad = deg_to_rad(lvgl_angle);
    
    // Triangle positioned between outer and inner arcs
    // Larger triangle (AWA, width=24): tip extends well past inner arc toward center
    // Smaller triangle (TWD, width=10): tip extends less far, base starts outside outer arc
    // Use triangle_width to determine which type
    bool is_large = (triangle_width > 15);
    int16_t tip_radius = is_large ? (inner_radius - 35) : (inner_radius - 15);
    int16_t base_radius = is_large ? (outer_radius - 1) : (outer_radius + 5);
    
    // Calculate triangle tip (pointing toward center)
    lv_point_t tip = {
        .x = center->x + (int16_t)(cosf(angle_rad) * tip_radius),
        .y = center->y - (int16_t)(sinf(angle_rad) * tip_radius)
    };
    
    // Calculate triangle base points (perpendicular to radial direction)
    float half_width_angle = atanf((float)triangle_width / 2.0f / (float)base_radius);
    
    lv_point_t base_left = {
        .x = center->x + (int16_t)(cosf(angle_rad + half_width_angle) * base_radius),
        .y = center->y - (int16_t)(sinf(angle_rad + half_width_angle) * base_radius)
    };
    lv_point_t base_right = {
        .x = center->x + (int16_t)(cosf(angle_rad - half_width_angle) * base_radius),
        .y = center->y - (int16_t)(sinf(angle_rad - half_width_angle) * base_radius)
    };
    
    if (filled) {
        // Draw filled triangle using lv_draw_triangle
        lv_draw_triangle_dsc_t tri_dsc;
        lv_draw_triangle_dsc_init(&tri_dsc);
        tri_dsc.base.layer = layer;
        tri_dsc.color = fill_color;
        tri_dsc.opa = LV_OPA_COVER;
        tri_dsc.p[0].x = tip.x;
        tri_dsc.p[0].y = tip.y;
        tri_dsc.p[1].x = base_left.x;
        tri_dsc.p[1].y = base_left.y;
        tri_dsc.p[2].x = base_right.x;
        tri_dsc.p[2].y = base_right.y;
        lv_draw_triangle(layer, &tri_dsc);
    } else {
        // Draw outline only
        lv_draw_line_dsc_t line_dsc;
        lv_draw_line_dsc_init(&line_dsc);
        line_dsc.base.layer = layer;
        line_dsc.color = fill_color;
        line_dsc.width = 2;
        line_dsc.opa = LV_OPA_COVER;
        
        // Line 1: tip to base_left
        line_dsc.p1.x = tip.x;
        line_dsc.p1.y = tip.y;
        line_dsc.p2.x = base_left.x;
        line_dsc.p2.y = base_left.y;
        lv_draw_line(layer, &line_dsc);
        
        // Line 2: base_left to base_right
        line_dsc.p1.x = base_left.x;
        line_dsc.p1.y = base_left.y;
        line_dsc.p2.x = base_right.x;
        line_dsc.p2.y = base_right.y;
        lv_draw_line(layer, &line_dsc);
        
        // Line 3: base_right to tip
        line_dsc.p1.x = base_right.x;
        line_dsc.p1.y = base_right.y;
        line_dsc.p2.x = tip.x;
        line_dsc.p2.y = tip.y;
        lv_draw_line(layer, &line_dsc);
    }
}

/**
 * Draw a catamaran icon (plan view, pointing up in rotated display)
 * Two hulls with two cross beams
 * 
 * Note: Display is rotated -90°, so we draw "horizontally" to appear vertical
 * 
 * @param layer Drawing layer
 * @param center Center point of the gauge
 * @param x_offset Horizontal offset from center (negative = toward bow/up in rotated view)
 */
static void draw_boat_icon(lv_layer_t *layer, lv_point_t *center, int16_t x_offset) {
    // Catamaran dimensions
    const int16_t hull_length = 58;     // Length of each hull (20% shorter)
    const int16_t hull_width = 10;      // Width of each hull (was 6)
    const int16_t hull_spacing = 24;    // Distance between hull centers (reduced to keep overall width)
    const int16_t bow_length = 16;      // Pointed bow section
    const int16_t beam_width = 3;       // Width of cross beams
    
    // Calculate boat center position
    int16_t cx = center->x + x_offset;
    int16_t cy = center->y;
    
    // Hull positions (top = starboard, bottom = port in rotated view)
    int16_t hull_top_y = cy - hull_spacing / 2;
    int16_t hull_bot_y = cy + hull_spacing / 2;
    
    // Bow and stern positions
    int16_t bow_x = cx - hull_length / 2;
    int16_t stern_x = cx + hull_length / 2;
    int16_t bow_end_x = bow_x + bow_length;  // Where bow transitions to parallel sides
    
    lv_draw_line_dsc_t line_dsc;
    lv_draw_line_dsc_init(&line_dsc);
    line_dsc.base.layer = layer;
    line_dsc.color = lv_color_black();
    line_dsc.width = 2;
    line_dsc.opa = LV_OPA_COVER;
    
    // ---- STARBOARD HULL (top in screen coords) ----
    // Bow point to upper edge
    line_dsc.p1.x = bow_x;
    line_dsc.p1.y = hull_top_y;
    line_dsc.p2.x = bow_end_x;
    line_dsc.p2.y = hull_top_y - hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Upper edge to stern
    line_dsc.p1.x = bow_end_x;
    line_dsc.p1.y = hull_top_y - hull_width / 2;
    line_dsc.p2.x = stern_x;
    line_dsc.p2.y = hull_top_y - hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Stern
    line_dsc.p1.x = stern_x;
    line_dsc.p1.y = hull_top_y - hull_width / 2;
    line_dsc.p2.x = stern_x;
    line_dsc.p2.y = hull_top_y + hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Lower edge from stern
    line_dsc.p1.x = stern_x;
    line_dsc.p1.y = hull_top_y + hull_width / 2;
    line_dsc.p2.x = bow_end_x;
    line_dsc.p2.y = hull_top_y + hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Lower edge to bow point
    line_dsc.p1.x = bow_end_x;
    line_dsc.p1.y = hull_top_y + hull_width / 2;
    line_dsc.p2.x = bow_x;
    line_dsc.p2.y = hull_top_y;
    lv_draw_line(layer, &line_dsc);
    
    // ---- PORT HULL (bottom in screen coords) ----
    // Bow point to upper edge
    line_dsc.p1.x = bow_x;
    line_dsc.p1.y = hull_bot_y;
    line_dsc.p2.x = bow_end_x;
    line_dsc.p2.y = hull_bot_y - hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Upper edge to stern
    line_dsc.p1.x = bow_end_x;
    line_dsc.p1.y = hull_bot_y - hull_width / 2;
    line_dsc.p2.x = stern_x;
    line_dsc.p2.y = hull_bot_y - hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Stern
    line_dsc.p1.x = stern_x;
    line_dsc.p1.y = hull_bot_y - hull_width / 2;
    line_dsc.p2.x = stern_x;
    line_dsc.p2.y = hull_bot_y + hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Lower edge from stern
    line_dsc.p1.x = stern_x;
    line_dsc.p1.y = hull_bot_y + hull_width / 2;
    line_dsc.p2.x = bow_end_x;
    line_dsc.p2.y = hull_bot_y + hull_width / 2;
    lv_draw_line(layer, &line_dsc);
    
    // Lower edge to bow point
    line_dsc.p1.x = bow_end_x;
    line_dsc.p1.y = hull_bot_y + hull_width / 2;
    line_dsc.p2.x = bow_x;
    line_dsc.p2.y = hull_bot_y;
    lv_draw_line(layer, &line_dsc);
    
    // ---- CROSS BEAMS ----
    // Forward beam (closer to bow)
    int16_t fwd_beam_x = bow_end_x + 8;
    line_dsc.p1.x = fwd_beam_x;
    line_dsc.p1.y = hull_top_y;
    line_dsc.p2.x = fwd_beam_x;
    line_dsc.p2.y = hull_bot_y;
    lv_draw_line(layer, &line_dsc);
    
    // Aft beam (closer to stern)
    int16_t aft_beam_x = stern_x - 12;
    line_dsc.p1.x = aft_beam_x;
    line_dsc.p1.y = hull_top_y;
    line_dsc.p2.x = aft_beam_x;
    line_dsc.p2.y = hull_bot_y;
    lv_draw_line(layer, &line_dsc);
}

/* ============================================================================
 * EVENT HANDLERS
 * ============================================================================ */

/**
 * Click handler - toggles between AWS and TWS display
 */
static void wind_widget_click_event_cb(lv_event_t *e) {
    lv_obj_t *widget = lv_event_get_target(e);
    wind_widget_toggle_mode(widget);
}

/* ============================================================================
 * INTERNAL UPDATE FUNCTIONS
 * ============================================================================ */

/**
 * Update the speed and mode labels
 */
static void update_speed_display(lv_obj_t *widget) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL || data->speed_label == NULL) return;
    
    // Update speed value
    float speed = data->show_tws ? data->tws_knots : data->aws_knots;
    char speed_text[16];
    snprintf(speed_text, sizeof(speed_text), "%.1f", speed);
    lv_label_set_text(data->speed_label, speed_text);
    
    // Update mode indicator
    if (data->mode_label != NULL) {
        lv_label_set_text(data->mode_label, data->show_tws ? "TWS" : "AWS");
    }
    
    lv_obj_invalidate(widget);
}

/* ============================================================================
 * PUBLIC API
 * ============================================================================ */

void wind_widget_set_awa(lv_obj_t *widget, float awa_degrees) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return;
    
    float old_angle = data->awa_degrees;
    data->awa_degrees = normalize_angle(awa_degrees);
    
    // Only redraw if angle changed significantly (avoid unnecessary redraws)
    if (fabsf(old_angle - data->awa_degrees) > 0.1f) {
        lv_obj_invalidate(widget);
    }
}

void wind_widget_set_aws(lv_obj_t *widget, float aws_knots) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return;
    
    data->aws_knots = aws_knots;
    if (!data->show_tws) {
        update_speed_display(widget);
    }
}

void wind_widget_set_tws(lv_obj_t *widget, float tws_knots) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return;
    
    data->tws_knots = tws_knots;
    if (data->show_tws) {
        update_speed_display(widget);
    }
}

void wind_widget_set_twd(lv_obj_t *widget, float twd_degrees) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return;
    
    float old_angle = data->twd_degrees;
    data->twd_degrees = normalize_angle(twd_degrees);
    
    // Only redraw if angle changed significantly
    if (fabsf(old_angle - data->twd_degrees) > 0.1f) {
        lv_obj_invalidate(widget);
    }
}

void wind_widget_set_mode(lv_obj_t *widget, bool show_tws) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return;
    
    data->show_tws = show_tws;
    update_speed_display(widget);
}

void wind_widget_toggle_mode(lv_obj_t *widget) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return;
    
    data->show_tws = !data->show_tws;
    update_speed_display(widget);
}

bool wind_widget_get_mode(lv_obj_t *widget) {
    wind_widget_data_t *data = (wind_widget_data_t*)lv_obj_get_user_data(widget);
    if (data == NULL) return false;
    
    return data->show_tws;
}
