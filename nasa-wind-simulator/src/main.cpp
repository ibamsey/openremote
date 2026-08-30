#include "scenarios.h"

#include "mwv_generator.h"

#include <string.h>

#ifndef NMEA_TX_PIN
#define NMEA_TX_PIN 17
#endif

#ifndef NMEA_BAUD
#define NMEA_BAUD 4800
#endif

#ifndef NMEA_INVERT_TX
#define NMEA_INVERT_TX 0
#endif

#ifndef NMEA_CRLF_DEFAULT
#define NMEA_CRLF_DEFAULT 1
#endif

#ifndef DEFAULT_RATE_HZ
#define DEFAULT_RATE_HZ 10
#endif

static HardwareSerial NmeaSerial(2);
static EmulatorConfig g_config;
static ScenarioState g_state;
static char g_line_buf[80];

static void print_help() {
    Serial.println(F("NASA Wind MWV emulator — commands:"));
    Serial.println(F("  help              this message"));
    Serial.println(F("  status            show current config"));
    Serial.println(F("  scenario NAME     steady|ramp|gust|dropout|replay"));
    Serial.println(F("  set awa DEG       apparent wind angle 0-359"));
    Serial.println(F("  set aws KTS       apparent wind speed knots"));
    Serial.println(F("  rate HZ           update rate (default 10)"));
    Serial.println(F("  crlf on|off       line ending (default off = CR only)"));
    Serial.println(F("  mirror on|off     copy NMEA to USB (default on)"));
    Serial.println(F("  tx on|off         enable NMEA UART output"));
    Serial.println(F("  fault N           bad checksum every N sentences (0=off)"));
}

static void print_status() {
    Serial.print(F("mode="));
    switch (g_config.mode) {
        case ScenarioMode::Steady: Serial.print(F("steady")); break;
        case ScenarioMode::Ramp: Serial.print(F("ramp")); break;
        case ScenarioMode::Gust: Serial.print(F("gust")); break;
        case ScenarioMode::Dropout: Serial.print(F("dropout")); break;
        case ScenarioMode::Replay: Serial.print(F("replay")); break;
    }
    Serial.print(F(" awa="));
    Serial.print(g_config.awa_degrees, 0);
    Serial.print(F(" aws="));
    Serial.print(g_config.aws_knots, 1);
    Serial.print(F(" rate="));
    Serial.print(g_config.rate_hz);
    Serial.print(F("Hz crlf="));
    Serial.print(g_config.crlf ? F("on") : F("off"));
    Serial.print(F(" mirror="));
    Serial.print(g_config.mirror_usb ? F("on") : F("off"));
    Serial.print(F(" tx="));
    Serial.print(g_config.transmit ? F("on") : F("off"));
    Serial.print(F(" fault="));
    Serial.println(g_config.fault_checksum_n);
}

static ScenarioMode parse_mode(const char* name) {
    if (strcasecmp(name, "steady") == 0) return ScenarioMode::Steady;
    if (strcasecmp(name, "ramp") == 0) return ScenarioMode::Ramp;
    if (strcasecmp(name, "gust") == 0) return ScenarioMode::Gust;
    if (strcasecmp(name, "dropout") == 0) return ScenarioMode::Dropout;
    if (strcasecmp(name, "replay") == 0) return ScenarioMode::Replay;
    return ScenarioMode::Replay;
}

static void handle_command(char* line) {
    char* cmd = strtok(line, " \r\n");
    if (cmd == nullptr) return;

    if (strcasecmp(cmd, "help") == 0 || strcasecmp(cmd, "?") == 0) {
        print_help();
        return;
    }
    if (strcasecmp(cmd, "status") == 0) {
        print_status();
        return;
    }
    if (strcasecmp(cmd, "scenario") == 0) {
        char* name = strtok(nullptr, " \r\n");
        if (name == nullptr) {
            Serial.println(F("usage: scenario steady|ramp|gust|dropout|replay"));
            return;
        }
        g_config.mode = parse_mode(name);
        g_config.transmit = (g_config.mode != ScenarioMode::Dropout);
        scenario_reset(g_state);
        Serial.print(F("scenario="));
        Serial.println(name);
        return;
    }
    if (strcasecmp(cmd, "set") == 0) {
        char* field = strtok(nullptr, " \r\n");
        char* val = strtok(nullptr, " \r\n");
        if (field == nullptr || val == nullptr) {
            Serial.println(F("usage: set awa|aws VALUE"));
            return;
        }
        if (strcasecmp(field, "awa") == 0) {
            g_config.awa_degrees = atof(val);
        } else if (strcasecmp(field, "aws") == 0) {
            g_config.aws_knots = atof(val);
        } else {
            Serial.println(F("unknown field (awa|aws)"));
        }
        return;
    }
    if (strcasecmp(cmd, "rate") == 0) {
        char* val = strtok(nullptr, " \r\n");
        if (val == nullptr) {
            Serial.println(F("usage: rate HZ"));
            return;
        }
        g_config.rate_hz = atoi(val);
        if (g_config.rate_hz < 1) g_config.rate_hz = 1;
        if (g_config.rate_hz > 20) g_config.rate_hz = 20;
        return;
    }
    if (strcasecmp(cmd, "crlf") == 0) {
        char* val = strtok(nullptr, " \r\n");
        if (val != nullptr) g_config.crlf = (strcasecmp(val, "on") == 0);
        return;
    }
    if (strcasecmp(cmd, "mirror") == 0) {
        char* val = strtok(nullptr, " \r\n");
        if (val != nullptr) g_config.mirror_usb = (strcasecmp(val, "on") == 0);
        return;
    }
    if (strcasecmp(cmd, "tx") == 0) {
        char* val = strtok(nullptr, " \r\n");
        if (val != nullptr) g_config.transmit = (strcasecmp(val, "on") == 0);
        return;
    }
    if (strcasecmp(cmd, "fault") == 0) {
        char* val = strtok(nullptr, " \r\n");
        if (val != nullptr) g_config.fault_checksum_n = atoi(val);
        return;
    }

    Serial.print(F("unknown: "));
    Serial.println(cmd);
}

void setup() {
    Serial.begin(115200);
    delay(500);

    NmeaSerial.begin(NMEA_BAUD, SERIAL_8N1, -1, NMEA_TX_PIN, NMEA_INVERT_TX);

    g_config.mode = ScenarioMode::Replay;
    g_config.rate_hz = DEFAULT_RATE_HZ;
    g_config.crlf = NMEA_CRLF_DEFAULT;
    g_config.mirror_usb = true;
    g_config.transmit = true;
    scenario_reset(g_state);

    Serial.println();
    Serial.println(F("=== NASA Wind MWV Emulator ==="));
    Serial.print(F("NMEA UART2 TX GPIO"));
    Serial.print(NMEA_TX_PIN);
    Serial.print(F(" @ "));
    Serial.print(NMEA_BAUD);
    Serial.print(F(" baud invert="));
    Serial.print(NMEA_INVERT_TX);
    Serial.print(F(" crlf="));
    Serial.print(g_config.crlf ? F("on") : F("off"));
    Serial.println(F(" default"));
    print_help();
    print_status();
}

void loop() {
    scenario_emit(NmeaSerial, Serial, g_config, g_state, g_line_buf, sizeof(g_line_buf));

    if (Serial.available()) {
        static char cmd_buf[96];
        size_t n = Serial.readBytesUntil('\n', cmd_buf, sizeof(cmd_buf) - 1);
        cmd_buf[n] = '\0';
        handle_command(cmd_buf);
    }

    yield();
}
