/*
 * OpenRemote Display Manager
 * 
 * Handles E-Paper display initialization and LVGL integration.
 * Based on: CrowPanel 5.79" E-ink display with LVGL 9.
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

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include <Arduino.h>
#include <SPI.h>
#include "config.h"

// GxEPD2 - E-Paper display library
#define ENABLE_GxEPD2_GFX 1
#include <GxEPD2_BW.h>

// LVGL - Graphics library
#include <lvgl.h>

// Display type for CrowPanel 5.79" E-Paper
// GDEY0579T93 792x272, SSD1683 controller
typedef GxEPD2_BW<GxEPD2_579_GDEY0579T93, GxEPD2_579_GDEY0579T93::HEIGHT> EPD_Display_t;

// Display state enum
enum DisplayState {
    DISPLAY_UNINITIALIZED = 0,
    DISPLAY_INITIALIZING,
    DISPLAY_READY,
    DISPLAY_BUSY,
    DISPLAY_ERROR
};

// Callback types
typedef std::function<void(DisplayState state)> DisplayStateCallback;
typedef std::function<void()> DisplayFlushCompleteCallback;

class DisplayManager {
public:
    DisplayManager();
    ~DisplayManager();
    
    // Initialization
    bool begin();
    // Minimal init for boot/status screens (no LVGL, no EEZ UI)
    bool beginMinimal();
    void loop();
    
    // State
    DisplayState getState() const { return _state; }
    bool isReady() const { return _state == DISPLAY_READY; }
    bool isBusy() const { return _state == DISPLAY_BUSY; }
    bool isScreenFlushed() const { return _screen_flushed; }
    
    // Display operations
    void refresh();
    void clear();
    void powerOn();
    void powerOff();
    void hibernate();  // Put display into deep sleep (hibernate + power off)
    
    // LVGL integration
    lv_display_t* getLvDisplay() { return _lv_display; }
    
    // Callbacks
    void onStateChange(DisplayStateCallback cb) { _state_callback = cb; }
    void onFlushComplete(DisplayFlushCompleteCallback cb) { _flush_complete_callback = cb; }
    
    // Direct access to GxEPD2 display (for advanced use)
    EPD_Display_t* getGxEPD2Display() { return _display; }

private:
    // Display hardware
    EPD_Display_t* _display;
    DisplayState _state;
    bool _screen_flushed;
    bool _power_on;
    
    // LVGL
    lv_display_t* _lv_display;
    static uint8_t _lv_buffer1[LVGL_BUFFER_SIZE];
    static uint8_t _lv_buffer2[LVGL_BUFFER_SIZE];
    
    // Callbacks
    DisplayStateCallback _state_callback;
    DisplayFlushCompleteCallback _flush_complete_callback;
    
    // Internal methods
    void _initHardware();
    void _initLVGL();
    void _setState(DisplayState new_state);
    
    // Static callbacks for LVGL
    static void _lvglFlushCallback(lv_display_t* disp, const lv_area_t* area, unsigned char* data);
    static uint32_t _lvglTickCallback();
    
    // Singleton pattern for static callbacks
    static DisplayManager* _instance;
};

#endif // DISPLAY_MANAGER_H
