/*
 * OpenRemote Date/Time Utilities
 * 
 * Converts UTC timestamps to BST (British Summer Time) with automatic DST handling.
 * Formats date and time for display.
 * 
 * ESP32-compatible implementation (no time.h dependency).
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

#include <Arduino.h>
#include "datetime_utils.h"

// BST (British Summer Time) DST rules:
// - Starts: Last Sunday in March at 01:00 UTC (becomes 02:00 BST)
// - Ends: Last Sunday in October at 01:00 UTC (becomes 01:00 GMT)
// - During BST: UTC+1
// - During GMT: UTC+0

static const char* DAY_NAMES[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

// Days in each month (non-leap year)
static const int DAYS_IN_MONTH[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

// Check if year is a leap year
static bool isLeapYear(int year) {
    return (year % 4 == 0 && year % 100 != 0) || (year % 400 == 0);
}

// Get day of week (0=Sunday, 1=Monday, etc.) using Zeller's congruence
static int getDayOfWeek(int year, int month, int day) {
    if (month < 3) {
        month += 12;
        year--;
    }
    int k = year % 100;
    int j = year / 100;
    int dayOfWeek = (day + (13 * (month + 1)) / 5 + k + k / 4 + j / 4 - 2 * j) % 7;
    // Convert to 0=Sunday format
    return (dayOfWeek + 5) % 7;
}

// Find last Sunday of a given month
static int findLastSunday(int year, int month) {
    int days = DAYS_IN_MONTH[month - 1];
    if (month == 2 && isLeapYear(year)) days = 29;
    
    for (int day = days; day >= 1; day--) {
        if (getDayOfWeek(year, month, day) == 0) {  // Sunday
            return day;
        }
    }
    return 0;  // Should never happen
}

// Check if a given UTC date/time is during BST
static bool isBST(int year, int month, int day, int hour) {
    // BST starts: Last Sunday in March at 01:00 UTC
    int last_sunday_march = findLastSunday(year, 3);
    
    // BST ends: Last Sunday in October at 01:00 UTC
    int last_sunday_oct = findLastSunday(year, 10);
    
    // Check if we're in BST period
    if (month > 3 && month < 10) {
        return true;  // Definitely BST (April-September)
    } else if (month == 3) {
        // March: BST starts on last Sunday at 01:00 UTC
        if (day > last_sunday_march) return true;
        if (day == last_sunday_march && hour >= 1) return true;
        return false;
    } else if (month == 10) {
        // October: BST ends on last Sunday at 01:00 UTC
        if (day < last_sunday_oct) return true;
        if (day == last_sunday_oct && hour < 1) return true;
        return false;
    } else {
        // November-February: GMT
        return false;
    }
}

// ============================================================================
// parseAndFormatUTC - Main datetime parsing and formatting function
// ============================================================================
//
// This function is the critical path for time display. If parsing fails, the
// time display will show "--:--" and datetime_valid will be set to false.
//
// Input format (ISO 8601):
//   "2026-01-26T18:30:00.000Z" (with milliseconds)
//   "2026-01-26T18:30:00Z"     (without milliseconds)
//
// Output formats:
//   time_buffer: "HH:MM"           (e.g., "18:30" or "19:30" in BST)
//   date_buffer: "Ddd DD:MM:YY"    (e.g., "Mon 26:01:26")
//
// Failure modes (returns false):
//   - Input string too short (< 19 chars)
//   - Missing expected separators ('-', 'T', ':')
//   - Invalid date/time component values
//   - Buffer too small
//
// Note: If time display freezes, check the [DATETIME] logs for parse failures.
// ============================================================================

/**
 * @brief Parse UTC timestamp and convert to BST, then format for display
 * 
 * @param utc_string    ISO 8601 UTC timestamp string
 * @param time_buffer   Output buffer for time (min 6 bytes for "HH:MM\0")
 * @param time_size     Size of time_buffer
 * @param date_buffer   Output buffer for date (min 13 bytes for "Ddd DD:MM:YY\0")
 * @param date_size     Size of date_buffer
 * @return true         Parsing succeeded, buffers contain formatted strings
 * @return false        Parsing failed, buffers unchanged
 */
bool parseAndFormatUTC(const String& utc_string, char* time_buffer, size_t time_size, 
                       char* date_buffer, size_t date_size) {
    // Validate output buffers before any processing
    // time_buffer needs 6 bytes: "HH:MM" + null terminator
    // date_buffer needs 13 bytes: "Ddd DD:MM:YY" + null terminator
    if (time_buffer == nullptr || date_buffer == nullptr || 
        time_size < 6 || date_size < 13) {
        return false;  // Invalid buffers
    }
    
    // Parse ISO 8601 format: "YYYY-MM-DDTHH:MM:SS[.SSS]Z"
    // Example: "2026-01-26T18:30:00.000Z"
    //           0123456789012345678901234
    //
    // Minimum valid length is 19 chars: "YYYY-MM-DDTHH:MM:SS"
    if (utc_string.length() < 19) return false;
    
    // Validate expected separators - helps catch malformed strings early
    // This prevents partial parsing of garbage data
    if (utc_string.charAt(4) != '-' ||   // YYYY-
        utc_string.charAt(7) != '-' ||   // MM-
        utc_string.charAt(10) != 'T' ||  // DDT
        utc_string.charAt(13) != ':' ||  // HH:
        utc_string.charAt(16) != ':') {  // MM:
        return false;  // Malformed ISO 8601 string
    }
    
    // Extract components using substring
    // Note: Arduino String::toInt() returns 0 on parse failure
    int year = utc_string.substring(0, 4).toInt();
    int month = utc_string.substring(5, 7).toInt();
    int day = utc_string.substring(8, 10).toInt();
    int hour = utc_string.substring(11, 13).toInt();
    int minute = utc_string.substring(14, 16).toInt();
    int second = utc_string.substring(17, 19).toInt();
    
    // Validate component ranges
    // Note: toInt() returns 0 on failure, so year < 2000 catches parse failures
    // for the year field. Month/day/hour checks catch invalid numeric values.
    if (year < 2000 || year > 2100 || month < 1 || month > 12 || 
        day < 1 || day > 31 || hour < 0 || hour > 23 || 
        minute < 0 || minute > 59 || second < 0 || second > 59) {
        return false;  // Invalid values
    }
    
    // Convert to BST
    bool in_bst = isBST(year, month, day, hour);
    if (in_bst) {
        hour += 1;  // Add 1 hour for BST
        if (hour >= 24) {
            hour -= 24;
            day += 1;
            // Handle month/year rollover
            int days_in_month = DAYS_IN_MONTH[month - 1];
            if (month == 2 && isLeapYear(year)) days_in_month = 29;
            if (day > days_in_month) {
                day = 1;
                month += 1;
                if (month > 12) {
                    month = 1;
                    year += 1;
                }
            }
        }
    }
    
    // Format time as "HH:MM"
    snprintf(time_buffer, time_size, "%02d:%02d", hour, minute);
    
    // Format date as "Ddd dd:mm:yy"
    int day_of_week = getDayOfWeek(year, month, day);
    int year_short = year % 100;
    snprintf(date_buffer, date_size, "%s %02d:%02d:%02d", 
             DAY_NAMES[day_of_week], day, month, year_short);
    
    return true;
}
