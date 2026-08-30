/**
 * Polarity test — NMEA 0183 uses inverted serial (idle LOW) vs TTL UART (idle HIGH).
 * Alternates normal / inverted TX on GPIO17 @ 4800 for 5s each.
 * Pi sniff should see $WIMWV,123,R,45.6 only during the inverted phase.
 */
#include <Arduino.h>
#include <HardwareSerial.h>

#ifndef NMEA_TX_PIN
#define NMEA_TX_PIN 17
#endif

static HardwareSerial NmeaSerial(2);
static const char LINE_A[] = "$WIMWV,123,R,45.6,N,A*74\r";

static void send_phase(bool invert, const char* label, uint32_t ms) {
    Serial.print(F(">>> "));
    Serial.print(label);
    Serial.print(invert ? F(" (invert=true)") : F(" (invert=false)"));
    Serial.println(F(" 5s"));
    NmeaSerial.end();
    NmeaSerial.begin(4800, SERIAL_8N1, -1, NMEA_TX_PIN, invert);
    uint32_t end = millis() + ms;
    while (millis() < end) {
        NmeaSerial.print(LINE_A);
        delay(500);
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println(F("=== POLARITY TEST — 5s TTL then 5s NMEA-inverted ==="));
    Serial.println(F("NMEA 0183 = idle LOW (invert TX). Standard TTL = idle HIGH."));
}

void loop() {
    send_phase(false, "TTL idle-HIGH", 5000);
    send_phase(true, "NMEA idle-LOW", 5000);
    Serial.println(F("--- cycle complete ---"));
}
