/*
 * OpenRemote Wind Widget Header
 * 
 * Custom LVGL widget for displaying wind direction and speed.
 * - Partial 300° scale (30° to 330°) with no-go zone at top
 * - Clockwise scale direction
 * - Upright labels inside the dial
 * - AWS/TWS toggle functionality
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

#ifndef WIND_WIDGET_H
#define WIND_WIDGET_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

// Widget dimensions (preserve from current implementation)
#define WIND_WIDGET_SIZE 272
#define WIND_WIDGET_DIAL_DIAMETER 260
#define WIND_WIDGET_DIAL_RADIUS (WIND_WIDGET_DIAL_DIAMETER / 2)

// Scale configuration
#define WIND_WIDGET_SCALE_START 30    // Start angle (starboard close-hauled)
#define WIND_WIDGET_SCALE_END 330      // End angle (port close-hauled)
#define WIND_WIDGET_SCALE_RANGE 300    // Total visible arc (excludes 60° no-go zone)

/**
 * @brief Create a wind widget
 * 
 * @param parent Parent object (typically a screen or container)
 * @return lv_obj_t* Pointer to the created widget, or NULL on failure
 */
lv_obj_t* wind_widget_create(lv_obj_t *parent);

/**
 * @brief Set apparent wind angle (AWA)
 * 
 * @param widget Wind widget object
 * @param awa_degrees Apparent wind angle in degrees (0-360)
 */
void wind_widget_set_awa(lv_obj_t *widget, float awa_degrees);

/**
 * @brief Set apparent wind speed (AWS)
 * 
 * @param widget Wind widget object
 * @param aws_knots Apparent wind speed in knots
 */
void wind_widget_set_aws(lv_obj_t *widget, float aws_knots);

/**
 * @brief Set true wind speed (TWS)
 * 
 * @param widget Wind widget object
 * @param tws_knots True wind speed in knots
 */
void wind_widget_set_tws(lv_obj_t *widget, float tws_knots);

/**
 * @brief Set true wind direction (TWD)
 * 
 * @param widget Wind widget object
 * @param twd_degrees True wind direction in degrees (0-360)
 */
void wind_widget_set_twd(lv_obj_t *widget, float twd_degrees);

/**
 * @brief Set display mode (AWS or TWS)
 * 
 * @param widget Wind widget object
 * @param show_tws true to show TWS, false to show AWS
 */
void wind_widget_set_mode(lv_obj_t *widget, bool show_tws);

/**
 * @brief Toggle between AWS and TWS display
 * 
 * @param widget Wind widget object
 */
void wind_widget_toggle_mode(lv_obj_t *widget);

/**
 * @brief Get current display mode
 * 
 * @param widget Wind widget object
 * @return true if showing TWS, false if showing AWS
 */
bool wind_widget_get_mode(lv_obj_t *widget);

#ifdef __cplusplus
}
#endif

#endif /* WIND_WIDGET_H */
