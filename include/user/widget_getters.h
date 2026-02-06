/*
 * OpenRemote Widget Getter Function Declarations
 * 
 * Header file for widget getter functions defined in src/user/widget_getters.cpp.
 * 
 * This header eliminates the need for manual extern declarations when adding
 * new widgets. Simply add the getter definition in widget_getters.cpp and
 * declare it here.
 * 
 * See docs/eez_widget_binding_guide.md for details.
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

#ifndef WIDGET_GETTERS_H
#define WIDGET_GETTERS_H

#include <lvgl.h>

// EEZ-Generated Widgets (objects_t)
lv_obj_t* get_widget_ui_sog(void);
lv_obj_t* get_widget_ui_sog_avg(void);
lv_obj_t* get_widget_ui_sog_max(void);
lv_obj_t* get_widget_ui_cog(void);
lv_obj_t* get_widget_ui_date(void);
lv_obj_t* get_widget_ui_time(void);
lv_obj_t* get_widget_ui_volts(void);

// Null getter for widgets not yet created or handled separately
lv_obj_t* get_widget_null(void);

// Temporary getters returning null until EEZ widgets are created
lv_obj_t* get_widget_ui_depth(void);
lv_obj_t* get_widget_ui_heading(void);
lv_obj_t* get_widget_ui_status(void);

#endif // WIDGET_GETTERS_H
