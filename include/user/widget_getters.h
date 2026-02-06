/*
 * Widget Getter Function Declarations
 * 
 * Header file for widget getter functions defined in src/user/widget_getters.cpp
 * 
 * This header eliminates the need for manual extern declarations when adding
 * new widgets. Simply add the getter definition in widget_getters.cpp and
 * declare it here.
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
