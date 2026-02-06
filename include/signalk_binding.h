/*
 * OpenRemote SignalK Metadata Binding System
 * 
 * Lightweight metadata-driven routing of SignalK data to UI widgets.
 * Compatible with EEZ Studio round-trip code generation.
 * 
 * See docs/eez_widget_binding_guide.md for adding new widgets.
 * See docs/adr/002-signalk-metadata-binding.md for design decisions.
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

#ifndef SIGNALK_BINDING_H
#define SIGNALK_BINDING_H

#include <Arduino.h>
#include <lvgl.h>
#include <pgmspace.h>  // For PROGMEM

// Forward declarations
struct InstrumentData;
// custom_objects_t is a typedef, not a struct - include screen_extensions.h where needed

// Conversion function pointer type
typedef float (*ConversionFunc)(float);

// Widget pointer getter function type
typedef lv_obj_t* (*WidgetGetterFunc)(void);

// Metadata for SignalK path → Widget binding
struct SignalKBinding {
    const char* signalk_path;        // PROGMEM: "environment.wind.speedApparent"
    const char* widget_name;         // PROGMEM: "ui_aws"
    float* storage_ptr;              // Pointer to InstrumentData field
    bool* valid_ptr;                 // Pointer to validity flag
    ConversionFunc converter;        // Conversion function (ms→knots, rad→deg, etc.)
    const char* format_string;       // PROGMEM: "%.1f" or "%.0f"
    const char* unit_suffix;         // PROGMEM: " kts" or "°" or ""
    bool is_angle;                   // Needs angle normalization?
    WidgetGetterFunc widget_getter;  // Function to get widget pointer
};

// Binding registry functions
void signalkBindingInit(void);
void signalkBindingHandleData(const String& path, float value);
void signalkBindingUpdateAllWidgets(void);
const SignalKBinding* signalkBindingGetByPath(const char* path);
int signalkBindingGetCount(void);
const SignalKBinding* signalkBindingGetAll(void);

#endif // SIGNALK_BINDING_H
