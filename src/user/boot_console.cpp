/*
 * OpenRemote Boot Console Implementation
 * 
 * Provides console output during boot sequence before display initialization.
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

#include "user/boot_console.h"

// Adafruit GFX fonts (available via GxEPD2_GFX when ENABLE_GxEPD2_GFX=1)
#include <Fonts/FreeMonoBold12pt7b.h>
#include <Fonts/FreeMono9pt7b.h>

BootConsole::BootConsole() = default;

void BootConsole::begin(EPD_Display_t* display) {
    _display = display;
}

void BootConsole::showHeader(const char* title) {
    _title = title ? title : "";
    // Intentionally do not render here; caller can batch updates then render once.
}

void BootConsole::setStatus(const String& status, bool render_now) {
    _status = status;
    if (render_now) render();
}

void BootConsole::logLine(const String& line, bool render_now) {
    // Shift up if full
    if (_line_count >= kMaxLines) {
        for (int i = 1; i < kMaxLines; i++) {
            _lines[i - 1] = _lines[i];
        }
        _lines[kMaxLines - 1] = line;
    } else {
        _lines[_line_count++] = line;
    }

    if (render_now) render();
}

void BootConsole::logError(const String& msg, bool render_now) {
    logLine(String("ERR: ") + msg, render_now);
}

void BootConsole::render() {
    if (_display == nullptr) return;

    // One full refresh only when asked (keep calls rare during WiFi handshake)
    _display->setFullWindow();
    _display->firstPage();
    do {
        _display->fillScreen(GxEPD_WHITE);

        int16_t y = 22;
        const int16_t x = 10;

        // Title
        _display->setTextColor(GxEPD_BLACK);
        _display->setFont(&FreeMonoBold12pt7b);
        _display->setCursor(x, y);
        _display->print(_title);

        // Status
        y += 28;
        _display->setFont(&FreeMono9pt7b);
        _display->setCursor(x, y);
        _display->print(_status);

        // Log lines
        y += 18;
        for (int i = 0; i < _line_count; i++) {
            _display->setCursor(x, y);
            _display->print(_lines[i]);
            y += 16;
            if (y > DISPLAY_HEIGHT - 10) break;
        }

    } while (_display->nextPage());
}

