/*
 * OpenRemote Date/Time Utilities Header
 * 
 * Converts UTC timestamps to BST (British Summer Time) with automatic DST handling.
 * ESP32-compatible implementation.
 * 
 * See docs/datetime-troubleshooting.md for troubleshooting guide.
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

#ifndef DATETIME_UTILS_H
#define DATETIME_UTILS_H

#include <Arduino.h>

// Parse UTC timestamp (ISO 8601 string) and format as BST time and date
// Returns true on success, false on parse error
bool parseAndFormatUTC(const String& utc_string, char* time_buffer, size_t time_size, 
                       char* date_buffer, size_t date_size);

#endif // DATETIME_UTILS_H
