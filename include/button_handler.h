/*
 * OpenRemote Button Handler
 * 
 * Handles physical button input for menu navigation.
 * Buttons are active-low (pressed = LOW).
 * 
 * GPIO Assignments:
 *   UP:    GPIO4
 *   ENTER: GPIO5  
 *   DOWN:  GPIO6
 * 
 * See docs/adr/003-gpio-interrupt-button-handling.md for design decisions.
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

#ifndef BUTTON_HANDLER_H
#define BUTTON_HANDLER_H

#include <Arduino.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// GPIO Pin Definitions
// ============================================================================

#define BUTTON_UP_PIN     4
#define BUTTON_ENTER_PIN  5
#define BUTTON_DOWN_PIN   6

// ============================================================================
// Button Event Types
// ============================================================================

typedef enum {
    BUTTON_NONE = 0,
    BUTTON_UP,
    BUTTON_DOWN,
    BUTTON_ENTER
} ButtonId;

typedef enum {
    BUTTON_EVENT_NONE = 0,
    BUTTON_EVENT_PRESSED,       // Button just pressed
    BUTTON_EVENT_RELEASED,      // Button just released
    BUTTON_EVENT_HELD,          // Button held for long press threshold
    BUTTON_EVENT_REPEAT,        // Button repeating (for held navigation)
    BUTTON_EVENT_SLEEP_REQUEST  // Button held for sleep threshold (4 seconds)
} ButtonEventType;

typedef struct {
    ButtonId button;
    ButtonEventType event;
    uint32_t duration_ms;       // How long button has been held
} ButtonEvent;

// ============================================================================
// Callback Type
// ============================================================================

/**
 * @brief Button event callback function type
 * 
 * @param event The button event that occurred
 */
typedef void (*ButtonCallback)(const ButtonEvent* event);

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize button handler
 * 
 * Configures GPIO pins as inputs with internal pull-ups.
 * Call this in setup() after display is initialized.
 */
void buttonHandlerInit(void);

/**
 * @brief Process button states
 * 
 * Call this frequently from the main loop (every ~10-20ms).
 * Handles debouncing and generates button events.
 */
void buttonHandlerLoop(void);

/**
 * @brief Register a callback for button events
 * 
 * @param callback Function to call when button events occur
 */
void buttonHandlerSetCallback(ButtonCallback callback);

/**
 * @brief Check if a specific button is currently pressed
 * 
 * @param button The button to check
 * @return true if pressed, false otherwise
 */
bool buttonHandlerIsPressed(ButtonId button);

/**
 * @brief Get the last button event (polling mode)
 * 
 * Returns the most recent event and clears it.
 * Alternative to callback-based handling.
 * 
 * @return ButtonEvent The last event, or BUTTON_EVENT_NONE if no new events
 */
ButtonEvent buttonHandlerGetEvent(void);

#ifdef __cplusplus
}
#endif

#endif /* BUTTON_HANDLER_H */
