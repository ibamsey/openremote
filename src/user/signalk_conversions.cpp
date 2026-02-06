/*
 * SignalK Conversion Functions
 * 
 * Centralized conversion functions for SignalK data.
 * All conversions delegate to MarineUnits namespace for consistency.
 * 
 * SignalK provides data in SI units (m/s, radians, Kelvin).
 * These functions convert to display units (knots, degrees, Celsius).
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
