/*
 * OpenRemote SignalK Conversion Function Declarations
 * 
 * Header file for conversion functions defined in src/user/signalk_conversions.cpp.
 * 
 * This header eliminates the need for manual extern declarations when adding
 * new conversion functions. Simply add the function definition in
 * signalk_conversions.cpp and declare it here.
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
