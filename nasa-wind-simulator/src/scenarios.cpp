#include "scenarios.h"

#include "mwv_generator.h"
#include "replay_data.h"

#include <math.h>
#include <string.h>

void scenario_reset(ScenarioState& state) {
    state.last_tx_ms = 0;
    state.start_ms = millis();
    state.replay_index = 0;
    state.sentence_count = 0;
}

static void send_line(HardwareSerial& nmea_uart, HardwareSerial& usb, const char* line,
                      const EmulatorConfig& cfg) {
    if (cfg.transmit) {
        nmea_uart.print(line);
    }
    if (cfg.mirror_usb) {
        usb.print(line);
    }
}

static bool build_steady_line(const EmulatorConfig& cfg, char* out, size_t out_size) {
    return mwv_format_sentence(out, out_size, static_cast<int>(cfg.awa_degrees + 0.5f),
                               cfg.aws_knots, true, cfg.crlf) > 0;
}

static bool build_ramp_line(const EmulatorConfig& cfg, ScenarioState& state, char* out,
                            size_t out_size) {
    float elapsed_s = (millis() - state.start_ms) / 1000.0f;
    float aws = cfg.aws_knots + fmodf(elapsed_s * 0.5f, 20.0f);
    float awa = cfg.awa_degrees + fmodf(elapsed_s * 2.0f, 360.0f);
    return mwv_format_sentence(out, out_size, static_cast<int>(awa + 0.5f), aws, true, cfg.crlf) > 0;
}

static bool build_gust_line(const EmulatorConfig& cfg, ScenarioState& state, char* out,
                            size_t out_size) {
    float aws = cfg.aws_knots;
    int phase = static_cast<int>((millis() - state.start_ms) / 1000) % 10;
    if (phase == 0) {
        aws += 8.0f;
    }
    return mwv_format_sentence(out, out_size, static_cast<int>(cfg.awa_degrees + 0.5f), aws, true,
                               cfg.crlf) > 0;
}

static bool build_replay_line(ScenarioState& state, char* out, size_t out_size, bool crlf) {
    if (REPLAY_SENTENCE_COUNT == 0) {
        return false;
    }
    const char* src = REPLAY_SENTENCES[state.replay_index % REPLAY_SENTENCE_COUNT];
    state.replay_index++;

    size_t len = strlen(src);
    if (len + 3 >= out_size) {
        return false;
    }
    strcpy(out, src);
    if (crlf) {
        strcat(out, "\r\n");
    } else {
        strcat(out, "\r");
    }
    return true;
}

static void maybe_corrupt_checksum(char* line, int sentence_count, int fault_n) {
    if (fault_n <= 0 || (sentence_count % fault_n) != 0) {
        return;
    }
    char* star = strchr(line, '*');
    if (star != nullptr && strlen(star) >= 3) {
        star[1] = (star[1] == '0') ? '1' : '0';
    }
}

bool scenario_emit(HardwareSerial& nmea_uart, HardwareSerial& usb, const EmulatorConfig& cfg,
                   ScenarioState& state, char* line_buf, size_t line_buf_size) {
    if (cfg.mode == ScenarioMode::Dropout || !cfg.transmit) {
        return false;
    }

    unsigned long interval_ms = cfg.rate_hz > 0 ? (1000UL / static_cast<unsigned long>(cfg.rate_hz)) : 100UL;
    unsigned long now = millis();
    if (state.last_tx_ms != 0 && (now - state.last_tx_ms) < interval_ms) {
        return false;
    }
    state.last_tx_ms = now;

    bool ok = false;
    switch (cfg.mode) {
        case ScenarioMode::Steady:
            ok = build_steady_line(cfg, line_buf, line_buf_size);
            break;
        case ScenarioMode::Ramp:
            ok = build_ramp_line(cfg, state, line_buf, line_buf_size);
            break;
        case ScenarioMode::Gust:
            ok = build_gust_line(cfg, state, line_buf, line_buf_size);
            break;
        case ScenarioMode::Replay:
            ok = build_replay_line(state, line_buf, line_buf_size, cfg.crlf);
            break;
        default:
            ok = build_steady_line(cfg, line_buf, line_buf_size);
            break;
    }

    if (!ok) {
        return false;
    }

    state.sentence_count++;
    maybe_corrupt_checksum(line_buf, state.sentence_count, cfg.fault_checksum_n);
    send_line(nmea_uart, usb, line_buf, cfg);
    return true;
}
