/*
 * OpenRemote Widget Getter Functions
 * 
 * Abstraction layer between metadata system and EEZ-generated widgets.
 * If EEZ changes widget names, only these functions need updating.
 * 
 * Add new getters here when you create widgets in EEZ Studio.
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

#include "../ui/screens.h"
#include "screen_extensions.h"
#include "signalk_binding.h"
#include "signalk_binding_macros.h"

// ============================================================================
// EEZ-Generated Widgets (objects_t)
// Add getter for each widget you create in EEZ Studio
// ============================================================================

DEFINE_EEZ_WIDGET_GETTER(ui_sog)

DEFINE_EEZ_WIDGET_GETTER(ui_sog_avg)

DEFINE_EEZ_WIDGET_GETTER(ui_sog_max)

DEFINE_EEZ_WIDGET_GETTER(ui_cog)

DEFINE_EEZ_WIDGET_GETTER(ui_date)

DEFINE_EEZ_WIDGET_GETTER(ui_time)

DEFINE_EEZ_WIDGET_GETTER(ui_volts)

// ============================================================================
// Null getter for widgets not yet created or handled separately
// ============================================================================

DEFINE_WIDGET_GETTER_EXPR(null, nullptr)

// Temporary getters returning null until EEZ widgets are created
DEFINE_WIDGET_GETTER_EXPR(ui_depth, nullptr)
DEFINE_WIDGET_GETTER_EXPR(ui_heading, nullptr)
DEFINE_WIDGET_GETTER_EXPR(ui_status, nullptr)
