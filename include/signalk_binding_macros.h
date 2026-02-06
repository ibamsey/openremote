/*
 * OpenRemote SignalK Binding Macros
 *
 * Purpose:
 * - Reduce repetitive boilerplate when adding new EEZ widgets + SignalK bindings.
 * - Keep all custom code compatible with EEZ Studio round-trip generation.
 *
 * Usage (high-level):
 * - In src/user/widget_getters.cpp:
 *     DEFINE_EEZ_WIDGET_GETTER(ui_aws)
 * 
 * See docs/eez_widget_binding_guide.md for complete usage guide.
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

#ifndef SIGNALK_BINDING_MACROS_H
#define SIGNALK_BINDING_MACROS_H

#include <Arduino.h>
#include <lvgl.h>
#include <pgmspace.h>

// ============================================================================
// Widget getter helpers
// ============================================================================

// Generates: lv_obj_t* get_widget_<widget_name>(void) { return objects.<widget_name>; }
// Requires: `objects` to be visible (include ../ui/screens.h in the compilation unit).
#define DEFINE_EEZ_WIDGET_GETTER(widget_name)            \
    lv_obj_t* get_widget_##widget_name(void) {           \
        return objects.widget_name;                      \
    }

// Generates: lv_obj_t* get_widget_<widget_name>(void) { return <expr>; }
// Useful for custom widgets, or temporarily returning nullptr.
#define DEFINE_WIDGET_GETTER_EXPR(widget_name, expr)     \
    lv_obj_t* get_widget_##widget_name(void) {           \
        return (expr);                                   \
    }

// ============================================================================
// Binding constants
// ============================================================================

// Path only (useful when multiple bindings share the same widget constant).
#define DEFINE_BINDING_PATH(base_name, signalk_path_literal)            \
    static const char PROGMEM path_##base_name[] = signalk_path_literal;

// Widget name only (useful when multiple paths map to the same widget).
#define DEFINE_BINDING_WIDGET(widget_name)                              \
    static const char PROGMEM widget_##widget_name[] = #widget_name;

// Generates two PROGMEM strings:
// - path_<base_name>[] = "<signalk_path_literal>"
// - widget_<widget_name>[] = "widget_name"
#define DEFINE_BINDING_CONSTANTS(base_name, signalk_path_literal, widget_name) \
    DEFINE_BINDING_PATH(base_name, signalk_path_literal)                        \
    DEFINE_BINDING_WIDGET(widget_name)

// ============================================================================
// Binding table entries
// ============================================================================

// Full entry where getter is derived from widget_name (get_widget_<widget_name>).
#define BINDING_ENTRY(base_name, widget_name, converter_fn, format_pgm, unit_pgm, is_angle_bool) \
    {                                                                                             \
        path_##base_name,                                                                         \
        widget_##widget_name,                                                                     \
        nullptr,                                                                                  \
        nullptr,                                                                                  \
        (converter_fn),                                                                           \
        (format_pgm),                                                                             \
        (unit_pgm),                                                                               \
        (is_angle_bool),                                                                          \
        get_widget_##widget_name                                                                  \
    }

// Entry variant where the getter function can be specified (e.g., get_widget_null).
#define BINDING_ENTRY_WITH_GETTER(base_name, widget_name, converter_fn, format_pgm, unit_pgm, is_angle_bool, getter_fn) \
    {                                                                                                                   \
        path_##base_name,                                                                                               \
        widget_##widget_name,                                                                                           \
        nullptr,                                                                                                        \
        nullptr,                                                                                                        \
        (converter_fn),                                                                                                 \
        (format_pgm),                                                                                                   \
        (unit_pgm),                                                                                                     \
        (is_angle_bool),                                                                                                \
        (getter_fn)                                                                                                     \
    }

// ============================================================================
// Init wiring helpers (signalkBindingInit)
// ============================================================================

// For the first clause in the chain.
#define INIT_BINDING_WIRING_IF(base_name, storage_field, valid_field)                 \
    if (strcmp_P(path, path_##base_name) == 0) {                                      \
        bindings[i].storage_ptr = &data_ptr->storage_field;                           \
        bindings[i].valid_ptr = &data_ptr->valid_field;                               \
    }

// For subsequent clauses in the chain.
#define INIT_BINDING_WIRING_ELSEIF(base_name, storage_field, valid_field)             \
    else if (strcmp_P(path, path_##base_name) == 0) {                                 \
        bindings[i].storage_ptr = &data_ptr->storage_field;                           \
        bindings[i].valid_ptr = &data_ptr->valid_field;                               \
    }

// Variant when there's no storage field (special cases like scale pointers).
#define INIT_BINDING_WIRING_ELSEIF_NO_STORAGE(base_name, valid_field)                 \
    else if (strcmp_P(path, path_##base_name) == 0) {                                 \
        bindings[i].storage_ptr = nullptr;                                            \
        bindings[i].valid_ptr = &data_ptr->valid_field;                               \
    }

// Variant for two paths mapping to the same storage/validity fields.
#define INIT_BINDING_WIRING_ELSEIF_OR2(base_name1, base_name2, storage_field, valid_field)   \
    else if (strcmp_P(path, path_##base_name1) == 0 || strcmp_P(path, path_##base_name2) == 0) { \
        bindings[i].storage_ptr = &data_ptr->storage_field;                                  \
        bindings[i].valid_ptr = &data_ptr->valid_field;                                      \
    }

// ============================================================================
// Reset helpers (InstrumentData::reset)
// ============================================================================

#define RESET_BINDING_FIELD(storage_field, valid_field) \
    do {                                                \
        storage_field = 0.0f;                            \
        valid_field = false;                             \
    } while (0)

#endif // SIGNALK_BINDING_MACROS_H

