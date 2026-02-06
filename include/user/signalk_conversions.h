/*
 * SignalK Conversion Function Declarations
 * 
 * Header file for conversion functions defined in src/user/signalk_conversions.cpp
 * 
 * This header eliminates the need for manual extern declarations when adding
 * new conversion functions. Simply add the function definition in
 * signalk_conversions.cpp and declare it here.
 */

#ifndef SIGNALK_CONVERSIONS_H
#define SIGNALK_CONVERSIONS_H

// Identity (no conversion)
float convert_identity(float x);

// Speed conversions
float convert_ms_to_knots(float x);

// Angle conversions
float convert_rad_to_deg(float x);

// Temperature conversions
float convert_kelvin_to_celsius(float x);

#endif // SIGNALK_CONVERSIONS_H
