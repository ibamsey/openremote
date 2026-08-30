/**
 * Minimal UART test — sends fixed $WIMWV sentences on GPIO17 @ 4800.
 * Build: pio run -e uart-test -t upload
 * Expected on Pi: $WIMWV,123,R,45.6,N,A*28 and $WIMWV,270,R,12.3,N,A*...
 */
#include <Arduino.h>
#include <HardwareSerial.h>

#ifndef NMEA_TX_PIN
#define NMEA_TX_PIN 17
#endif

#ifndef NMEA_INVERT_TX
#define NMEA_INVERT_TX 0
#endif

static HardwareSerial NmeaSerial(2);

// Test pattern A: AWA=123 AWS=45.6 — easy to grep on Pi
static const char LINE_A[] = "$WIMWV,123,R,45.6,N,A*74\r";
// Test pattern B: AWA=270 AWS=12.3
static const char LINE_B[] = "$WIMWV,270,R,12.3,N,A*76\r";

void setup() {
    Serial.begin(115200);
    NmeaSerial.begin(4800, SERIAL_8N1, -1, NMEA_TX_PIN, NMEA_INVERT_TX);
    delay(500);
    Serial.println();
    Serial.println(F("=== UART TEST firmware ==="));
    Serial.print(F("TX GPIO")); Serial.print(NMEA_TX_PIN);
    Serial.print(F(" @ 4800 invert=")); Serial.println(NMEA_INVERT_TX);
    Serial.println(F("Alternates LINE_A / LINE_B every 500ms"));
    Serial.print(F("A: ")); Serial.println(LINE_A);
    Serial.print(F("B: ")); Serial.println(LINE_B);
}

void loop() {
    static bool toggle = false;
    const char* line = toggle ? LINE_B : LINE_A;
    toggle = !toggle;
    NmeaSerial.print(line);
    Serial.print(F("TX ")); Serial.print(line);
    delay(500);
}
