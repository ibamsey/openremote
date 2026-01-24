/*
 * SignalK Metadata Binding System
 * 
 * Lightweight metadata-driven routing of SignalK data to UI widgets
 * Compatible with EEZ Studio round-trip code generation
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
