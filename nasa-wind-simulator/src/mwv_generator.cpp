#include "mwv_generator.h"

#include <stdio.h>
#include <string.h>

uint8_t mwv_nmea_checksum(const char* sentence) {
    if (sentence == nullptr || sentence[0] != '$') {
        return 0;
    }
    uint8_t cs = 0;
    for (const char* p = sentence + 1; *p != '\0' && *p != '*'; ++p) {
        cs ^= static_cast<uint8_t>(*p);
    }
    return cs;
}

bool mwv_verify_sentence(const char* sentence) {
    if (sentence == nullptr || sentence[0] != '$') {
        return false;
    }
    const char* star = strchr(sentence, '*');
    if (star == nullptr || strlen(star) < 3) {
        return false;
    }
    unsigned expected = 0;
    if (sscanf(star + 1, "%2x", &expected) != 1) {
        return false;
    }
    return mwv_nmea_checksum(sentence) == static_cast<uint8_t>(expected);
}

size_t mwv_format_sentence(char* out, size_t out_size, int angle_deg, float speed_knots,
                           bool valid, bool crlf) {
    if (out == nullptr || out_size < 24) {
        return 0;
    }

    while (angle_deg < 0) {
        angle_deg += 360;
    }
    angle_deg %= 360;

    char body[48];
    int body_len = snprintf(body, sizeof(body), "WIMWV,%d,R,%.1f,N,%c", angle_deg, speed_knots,
                            valid ? 'A' : 'V');
    if (body_len <= 0 || static_cast<size_t>(body_len) >= sizeof(body)) {
        return 0;
    }

    uint8_t cs = 0;
    for (int i = 0; i < body_len; ++i) {
        cs ^= static_cast<uint8_t>(body[i]);
    }

    const char* ending = crlf ? "\r\n" : "\r";
    int n = snprintf(out, out_size, "$%s*%02X%s", body, cs, ending);
    if (n <= 0 || static_cast<size_t>(n) >= out_size) {
        return 0;
    }
    return static_cast<size_t>(n);
}
