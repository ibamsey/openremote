/*
 * OpenRemote Instrument Data Handler
 * 
 * Manages marine instrument data from SignalK and updates LVGL UI.
 * Uses metadata-driven binding system for automatic widget updates.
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

#ifndef INSTRUMENT_DATA_H
#define INSTRUMENT_DATA_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include "signalk_client.h"

// ============================================================================
// Unit Conversion Utilities
// ============================================================================

namespace MarineUnits {
    // Speed conversions
    inline float msToKnots(float ms) { return ms * 1.94384f; }
    inline float knotsToMs(float knots) { return knots / 1.94384f; }
    
    // Angle conversions
    inline float radToDegrees(float rad) { return rad * 180.0f / 3.14159265359f; }
    inline float degreesToRad(float deg) { return deg * 3.14159265359f / 180.0f; }
    
    // Normalize angle to 0-360 degrees
    inline float normalizeAngle(float angle) {
        while (angle < 0) angle += 360.0f;
        while (angle >= 360.0f) angle -= 360.0f;
        return angle;
    }
    
    // Temperature conversions
    inline float kelvinToCelsius(float kelvin) { return kelvin - 273.15f; }
    inline float celsiusToKelvin(float celsius) { return celsius + 273.15f; }
}

// ============================================================================
// Public API
// ============================================================================

// Initialize instrument data handler (call in setup())
void instrumentDataInit();

// Handle incoming SignalK data (call from SignalK data callback)
void instrumentDataHandleSignalK(const String& path, const SignalKValue& value);

// Handle datetime string (call from SignalK string value callback)
void instrumentDataHandleDateTime(const String& utc_datetime_string);

// Update the UI with current instrument data (call periodically from loop())
void instrumentDataUpdateUI();

// Get a copy of current instrument data (thread-safe)
InstrumentData instrumentDataGet();

// Check if data is valid and recent
bool instrumentDataIsValid(unsigned long stale_threshold_ms = 30000);

// Invalidate all data (call when SignalK disconnects)
void instrumentDataInvalidate();

// Get pointer to InstrumentData for metadata binding system (use with caution!)
// Returns pointer to internal data - caller must hold mutex
InstrumentData* instrumentDataGetPtr(void);

#endif // INSTRUMENT_DATA_H
