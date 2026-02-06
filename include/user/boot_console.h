/*
 * OpenRemote Boot Console
 *
 * Minimal, low-overhead startup "screen" rendered directly with GxEPD2 text.
 * Intended usage:
 * - Bring up display hardware only (DisplayManager::beginMinimal)
 * - Render a few status lines during WiFi scan/connect
 * - Avoid frequent refreshes during WiFi handshake (render only on key transitions)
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

#ifndef BOOT_CONSOLE_H
#define BOOT_CONSOLE_H

#include <Arduino.h>
#include "display_manager.h"

class BootConsole {
public:
    BootConsole();

    // Attach the underlying e-paper driver
    void begin(EPD_Display_t* display);

    // Clear screen and show a title/header
    // Note: does not render immediately; call setStatus/logLine with render_now=true to redraw.
    void showHeader(const char* title);

    // Update a one-line status. If render_now is false, it just updates the buffer.
    void setStatus(const String& status, bool render_now);

    // Append a log line (keeps the last N lines). If render_now is true, redraws.
    void logLine(const String& line, bool render_now);

    // Convenience for errors (prefixed) and optional redraw
    void logError(const String& msg, bool render_now);

private:
    void render();

    EPD_Display_t* _display = nullptr;

    static constexpr int kMaxLines = 10;
    String _lines[kMaxLines];
    int _line_count = 0;

    String _title;
    String _status;
};

#endif // BOOT_CONSOLE_H

