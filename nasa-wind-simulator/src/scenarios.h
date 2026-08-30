#pragma once

#include <HardwareSerial.h>

enum class ScenarioMode {
    Steady,
    Ramp,
    Gust,
    Dropout,
    Replay,
};

struct EmulatorConfig {
    ScenarioMode mode = ScenarioMode::Replay;
    float awa_degrees = 246.0f;
    float aws_knots = 5.6f;
    int rate_hz = 10;
    bool crlf = false;
    bool mirror_usb = true;
    bool transmit = true;
    int fault_checksum_n = 0;  // inject bad checksum every N sentences (0=off)
};

struct ScenarioState {
    unsigned long last_tx_ms = 0;
    unsigned long start_ms = 0;
    size_t replay_index = 0;
    int sentence_count = 0;
};

void scenario_reset(ScenarioState& state);
bool scenario_emit(HardwareSerial& nmea_uart, HardwareSerial& usb, const EmulatorConfig& cfg,
                   ScenarioState& state, char* line_buf, size_t line_buf_size);
