/**
 * Pin scan test — sends LINE_A on GPIO17, 4, 16, 2 for 5s each (4800 baud).
 * Pi sniff 25s should show which pin reaches ttyAMA4.
 */
#include <Arduino.h>
#include <HardwareSerial.h>

static const char LINE_A[] = "$WIMWV,123,R,45.6,N,A*74\r";

static const int PINS[] = {17, 4, 16, 2};
static const char* PIN_NAMES[] = {"GPIO17", "GPIO4", "GPIO16", "GPIO2"};

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println(F("=== PIN SCAN test — 5s per pin @ 4800 ==="));
}

void send_on_pin(int pin, const char* name, uint32_t ms) {
    Serial.print(F(">>> ")); Serial.print(name); Serial.println(F(" TX 5s"));
    HardwareSerial uart(2);
    uart.end();
    uart.begin(4800, SERIAL_8N1, -1, pin);
    uint32_t end = millis() + ms;
    while (millis() < end) {
        uart.print(LINE_A);
        Serial.print(F("  ")); Serial.print(LINE_A);
        delay(500);
    }
    uart.end();
}

void loop() {
    for (size_t i = 0; i < sizeof(PINS) / sizeof(PINS[0]); ++i) {
        send_on_pin(PINS[i], PIN_NAMES[i], 5000);
    }
    Serial.println(F("--- cycle complete, repeating ---"));
}
