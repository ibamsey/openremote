/*
 * OpenRemote SignalK Conversion Functions
 * 
 * Centralized conversion functions for SignalK data.
 * All conversions delegate to MarineUnits namespace for consistency.
 * 
 * SignalK provides data in SI units (m/s, radians, Kelvin).
 * These functions convert to display units (knots, degrees, Celsius).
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

#include "signalk_binding.h"
#include "../include/instrument_data.h"

// Identity (no conversion)
float convert_identity(float x) { 
    return x; 
}

// Speed conversions
float convert_ms_to_knots(float x) { 
    return MarineUnits::msToKnots(x); 
}

// Angle conversions
float convert_rad_to_deg(float x) { 
    return MarineUnits::radToDegrees(x); 
}

// Temperature conversions
float convert_kelvin_to_celsius(float x) { 
    return MarineUnits::kelvinToCelsius(x); 
}
