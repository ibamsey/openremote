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
#include "signalk_binding_macros.h"

// ============================================================================
// EEZ-Generated Widgets (objects_t)
// Add getter for each widget you create in EEZ Studio
// ============================================================================

DEFINE_EEZ_WIDGET_GETTER(ui_aws)

DEFINE_EEZ_WIDGET_GETTER(ui_sog)

DEFINE_EEZ_WIDGET_GETTER(ui_sog_avg)

DEFINE_EEZ_WIDGET_GETTER(ui_sog_max)

DEFINE_EEZ_WIDGET_GETTER(ui_cog)

// ui_date and ui_time exist in EEZ-generated code
DEFINE_EEZ_WIDGET_GETTER(ui_date)
DEFINE_EEZ_WIDGET_GETTER(ui_time)

// ============================================================================
// Null getter for widgets not yet created or handled separately
// ============================================================================

DEFINE_WIDGET_GETTER_EXPR(null, nullptr)

// Temporary getters returning null until EEZ widgets are created
DEFINE_WIDGET_GETTER_EXPR(ui_depth, nullptr)
DEFINE_WIDGET_GETTER_EXPR(ui_heading, nullptr)
DEFINE_WIDGET_GETTER_EXPR(ui_status, nullptr)
