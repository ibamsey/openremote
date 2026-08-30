#pragma once

#include <stddef.h>
#include <stdint.h>

// Build $WIMWV sentence with XOR checksum. Returns bytes written (excluding null).
size_t mwv_format_sentence(char* out, size_t out_size, int angle_deg, float speed_knots,
                           bool valid, bool crlf);

uint8_t mwv_nmea_checksum(const char* sentence);

// Validate checksum on a complete sentence (must include $ ... *HH).
bool mwv_verify_sentence(const char* sentence);
