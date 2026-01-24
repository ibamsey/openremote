/*
 * Widget Getter Functions
 * 
 * Abstraction layer between metadata system and EEZ-generated widgets
 * If EEZ changes widget names, only these functions need updating
 * 
 * Add new getters here when you create widgets in EEZ Studio
 */

#include "../ui/screens.h"
#include "screen_extensions.h"
#include "signalk_binding.h"

// ============================================================================
// EEZ-Generated Widgets (objects_t)
// Add getter for each widget you create in EEZ Studio
// ============================================================================

lv_obj_t* get_widget_ui_aws(void) { 
    return objects.ui_aws; 
}

lv_obj_t* get_widget_ui_sog(void) { 
    return objects.ui_sog; 
}

lv_obj_t* get_widget_ui_sog_avg(void) { 
    return objects.ui_sog_avg; 
}

// Placeholders for widgets to be created in EEZ Studio
// Uncomment and update when you add these widgets in EEZ:

// lv_obj_t* get_widget_ui_depth(void) { 
//     return objects.ui_depth;  // Create this in EEZ Studio
// }

// lv_obj_t* get_widget_ui_cog(void) { 
//     return objects.ui_cog;  // Create this in EEZ Studio
// }

// lv_obj_t* get_widget_ui_heading(void) { 
//     return objects.ui_heading;  // Create this in EEZ Studio
// }

// ============================================================================
// Null getter for widgets not yet created or handled separately
// ============================================================================

lv_obj_t* get_widget_null(void) { 
    return nullptr; 
}

// Temporary getters returning null until EEZ widgets are created
lv_obj_t* get_widget_ui_depth(void) { return nullptr; }
lv_obj_t* get_widget_ui_cog(void) { return nullptr; }
lv_obj_t* get_widget_ui_heading(void) { return nullptr; }
lv_obj_t* get_widget_ui_status(void) { return nullptr; }
