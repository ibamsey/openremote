/*
 * Date/Time Utilities Header
 * 
 * Converts UTC timestamps to BST (British Summer Time) with automatic DST handling
 * ESP32-compatible implementation
 */

#ifndef DATETIME_UTILS_H
#define DATETIME_UTILS_H

#include <Arduino.h>

// Parse UTC timestamp (ISO 8601 string) and format as BST time and date
// Returns true on success, false on parse error
bool parseAndFormatUTC(const String& utc_string, char* time_buffer, size_t time_size, 
                       char* date_buffer, size_t date_size);

#endif // DATETIME_UTILS_H
