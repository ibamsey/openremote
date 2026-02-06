/*
 * OpenRemote Button Handler Implementation
 * 
 * Uses GPIO interrupts with FreeRTOS queue for responsive button detection.
 * ISR captures raw GPIO events (pin + state + timestamp) and posts to a queue.
 * Main loop drains queue, performs software debouncing, and fires callbacks.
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

#include "button_handler.h"
#include "config.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// ============================================================================
// Configuration
// ============================================================================

// Debounce time in milliseconds
#define DEBOUNCE_MS          50

// Long press threshold for HELD event
#define LONG_PRESS_MS        500

// Repeat rate for held buttons (navigation)
#define REPEAT_INITIAL_MS    400
#define REPEAT_RATE_MS       150

// Queue depth for ISR-to-task communication
#define BUTTON_QUEUE_SIZE    16

// ============================================================================
// ISR Event Structure (posted from ISR to queue)
// ============================================================================

typedef struct {
    uint8_t pin;
    bool    pressed;    // true = pressed (active-low inverted)
    uint32_t timestamp; // millis() at time of interrupt
} ButtonISREvent;

// ============================================================================
// Internal State
// ============================================================================

typedef struct {
    uint8_t pin;
    bool last_raw_state;        // Last raw reading (true = pressed)
    bool debounced_state;       // Debounced state
    bool event_fired;           // Has PRESSED event been fired?
    bool held_fired;            // Has HELD event been fired?
    bool sleep_fired;           // Has SLEEP_REQUEST event been fired?
    uint32_t last_change_ms;    // Time of last state change (for debounce)
    uint32_t press_start_ms;    // Time when button was pressed
    uint32_t last_repeat_ms;    // Time of last repeat event
} ButtonState;

static ButtonState _buttons[3];
static ButtonCallback _callback = nullptr;
static ButtonEvent _pending_event = {BUTTON_NONE, BUTTON_EVENT_NONE, 0};
static bool _initialized = false;

// FreeRTOS queue for ISR-to-task communication
static QueueHandle_t _button_queue = nullptr;

// ============================================================================
// GPIO ISR Handler (runs in interrupt context - minimal work only!)
// ============================================================================

static void IRAM_ATTR button_isr_handler(void* arg) {
    uint8_t pin = (uint8_t)(uintptr_t)arg;
    
    ButtonISREvent evt;
    evt.pin = pin;
    evt.pressed = (gpio_get_level((gpio_num_t)pin) == 0); // Active-low
    evt.timestamp = (uint32_t)xTaskGetTickCountFromISR(); // Tick count (converted to ms later)
    
    BaseType_t xHigherPriorityTaskWoken = pdFALSE;
    xQueueSendFromISR(_button_queue, &evt, &xHigherPriorityTaskWoken);
    
    if (xHigherPriorityTaskWoken) {
        portYIELD_FROM_ISR();
    }
}

// ============================================================================
// Internal Functions
// ============================================================================

/**
 * Map button index to ButtonId
 */
static ButtonId index_to_button_id(int index) {
    switch (index) {
        case 0: return BUTTON_UP;
        case 1: return BUTTON_ENTER;
        case 2: return BUTTON_DOWN;
        default: return BUTTON_NONE;
    }
}

/**
 * Map pin number to button index
 */
static int pin_to_index(uint8_t pin) {
    for (int i = 0; i < 3; i++) {
        if (_buttons[i].pin == pin) return i;
    }
    return -1;
}

/**
 * Fire a button event (via callback and/or pending event)
 */
static void fire_event(ButtonId button, ButtonEventType event_type, uint32_t duration) {
    ButtonEvent event = {
        .button = button,
        .event = event_type,
        .duration_ms = duration
    };
    
    // Debug output arrays
    const char* btn_names[] = {"NONE", "UP", "DOWN", "ENTER"};
    const char* evt_names[] = {"NONE", "PRESSED", "RELEASED", "HELD", "REPEAT", "SLEEP_REQUEST"};
    
    // Store as pending event for polling mode
    _pending_event = event;
    
    // Call callback if registered
    if (_callback != nullptr) {
        _callback(&event);
    }
    
    // Log significant events only (reduce serial overhead)
    if (event_type == BUTTON_EVENT_SLEEP_REQUEST || event_type == BUTTON_EVENT_HELD) {
        Serial.printf("[BTN] %s %s (held %lums)\n", 
            btn_names[button], evt_names[event_type], duration);
    }
}

// ============================================================================
// Public API Implementation
// ============================================================================

void buttonHandlerInit(void) {
    // Create FreeRTOS queue for ISR events
    _button_queue = xQueueCreate(BUTTON_QUEUE_SIZE, sizeof(ButtonISREvent));
    if (_button_queue == nullptr) {
        Serial.println("[BTN] ERROR: Failed to create button queue!");
        return;
    }
    
    // Configure GPIO pins with internal pull-ups
    pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
    pinMode(BUTTON_ENTER_PIN, INPUT_PULLUP);
    pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
    
    // Initialize button states
    _buttons[0].pin = BUTTON_UP_PIN;
    _buttons[1].pin = BUTTON_ENTER_PIN;
    _buttons[2].pin = BUTTON_DOWN_PIN;
    
    uint32_t now = millis();
    for (int i = 0; i < 3; i++) {
        _buttons[i].last_raw_state = false;
        _buttons[i].debounced_state = false;
        _buttons[i].event_fired = false;
        _buttons[i].held_fired = false;
        _buttons[i].sleep_fired = false;
        _buttons[i].last_change_ms = now;
        _buttons[i].press_start_ms = 0;
        _buttons[i].last_repeat_ms = 0;
    }
    
    _callback = nullptr;
    _pending_event = {BUTTON_NONE, BUTTON_EVENT_NONE, 0};
    
    // Install GPIO ISR service (shared across all pins)
    gpio_install_isr_service(0);
    
    // Attach interrupts for each button (ANYEDGE = both press and release)
    gpio_isr_handler_add((gpio_num_t)BUTTON_UP_PIN, button_isr_handler, (void*)(uintptr_t)BUTTON_UP_PIN);
    gpio_set_intr_type((gpio_num_t)BUTTON_UP_PIN, GPIO_INTR_ANYEDGE);
    
    gpio_isr_handler_add((gpio_num_t)BUTTON_ENTER_PIN, button_isr_handler, (void*)(uintptr_t)BUTTON_ENTER_PIN);
    gpio_set_intr_type((gpio_num_t)BUTTON_ENTER_PIN, GPIO_INTR_ANYEDGE);
    
    gpio_isr_handler_add((gpio_num_t)BUTTON_DOWN_PIN, button_isr_handler, (void*)(uintptr_t)BUTTON_DOWN_PIN);
    gpio_set_intr_type((gpio_num_t)BUTTON_DOWN_PIN, GPIO_INTR_ANYEDGE);
    
    _initialized = true;
    
    Serial.println("[BTN] Button handler initialized (interrupt-driven)");
    Serial.printf("[BTN] Pins: UP=%d, ENTER=%d, DOWN=%d\n", 
        BUTTON_UP_PIN, BUTTON_ENTER_PIN, BUTTON_DOWN_PIN);
}

void buttonHandlerLoop(void) {
    if (!_initialized || _button_queue == nullptr) return;
    
    uint32_t now = millis();
    
    // ====================================================================
    // Step 1: Drain ISR queue and update raw states
    // ====================================================================
    ButtonISREvent isr_evt;
    while (xQueueReceive(_button_queue, &isr_evt, 0) == pdTRUE) {
        int idx = pin_to_index(isr_evt.pin);
        if (idx < 0) continue;
        
        ButtonState* btn = &_buttons[idx];
        bool new_raw = isr_evt.pressed;
        
        // Update raw state and record change time
        if (new_raw != btn->last_raw_state) {
            btn->last_raw_state = new_raw;
            // Convert tick count to approximate millis
            btn->last_change_ms = pdTICKS_TO_MS(isr_evt.timestamp);
        }
    }
    
    // ====================================================================
    // Step 2: Process debouncing and generate events (same logic as before)
    // ====================================================================
    for (int i = 0; i < 3; i++) {
        ButtonState* btn = &_buttons[i];
        
        // Debounce: only update debounced state if stable for DEBOUNCE_MS
        if ((now - btn->last_change_ms) >= DEBOUNCE_MS) {
            bool prev_debounced = btn->debounced_state;
            btn->debounced_state = btn->last_raw_state;
            
            // State changed after debounce
            if (btn->debounced_state != prev_debounced) {
                ButtonId button_id = index_to_button_id(i);
                
                if (btn->debounced_state) {
                    // Button just pressed
                    btn->press_start_ms = now;
                    btn->event_fired = true;
                    btn->held_fired = false;
                    btn->last_repeat_ms = now;
                    fire_event(button_id, BUTTON_EVENT_PRESSED, 0);
                } else {
                    // Button just released
                    uint32_t duration = now - btn->press_start_ms;
                    fire_event(button_id, BUTTON_EVENT_RELEASED, duration);
                    btn->event_fired = false;
                    btn->held_fired = false;
                    btn->sleep_fired = false;
                }
            }
        }
        
        // Handle held button events
        if (btn->debounced_state && btn->event_fired) {
            uint32_t held_duration = now - btn->press_start_ms;
            ButtonId button_id = index_to_button_id(i);
            
            // Fire HELD event once after threshold
            if (!btn->held_fired && held_duration >= LONG_PRESS_MS) {
                btn->held_fired = true;
                fire_event(button_id, BUTTON_EVENT_HELD, held_duration);
            }
            
            // Fire SLEEP_REQUEST event for ENTER button after 4 seconds
            if (button_id == BUTTON_ENTER && !btn->sleep_fired) {
                // Log progress every second while holding
                static unsigned long last_progress_log = 0;
                if (now - last_progress_log >= 1000) {
                    last_progress_log = now;
                    Serial.printf("[BTN] ENTER held: %lums / %dms (sleep threshold)\n", 
                        held_duration, SLEEP_HOLD_THRESHOLD_MS);
                }
                
                if (held_duration >= SLEEP_HOLD_THRESHOLD_MS) {
                    btn->sleep_fired = true;
                    Serial.printf("[BTN] ENTER held for %dms - triggering sleep!\n", SLEEP_HOLD_THRESHOLD_MS);
                    fire_event(button_id, BUTTON_EVENT_SLEEP_REQUEST, held_duration);
                }
            }
            
            // Fire REPEAT events for navigation buttons (UP/DOWN)
            if (btn->held_fired && (button_id == BUTTON_UP || button_id == BUTTON_DOWN)) {
                uint32_t time_since_held = held_duration - LONG_PRESS_MS;
                uint32_t repeat_interval = (time_since_held < REPEAT_INITIAL_MS) 
                    ? REPEAT_INITIAL_MS : REPEAT_RATE_MS;
                
                if ((now - btn->last_repeat_ms) >= repeat_interval) {
                    btn->last_repeat_ms = now;
                    fire_event(button_id, BUTTON_EVENT_REPEAT, held_duration);
                }
            }
        }
    }
}

void buttonHandlerSetCallback(ButtonCallback callback) {
    _callback = callback;
}

bool buttonHandlerIsPressed(ButtonId button) {
    if (!_initialized) return false;
    
    switch (button) {
        case BUTTON_UP:    return _buttons[0].debounced_state;
        case BUTTON_ENTER: return _buttons[1].debounced_state;
        case BUTTON_DOWN:  return _buttons[2].debounced_state;
        default:           return false;
    }
}

ButtonEvent buttonHandlerGetEvent(void) {
    ButtonEvent event = _pending_event;
    _pending_event = {BUTTON_NONE, BUTTON_EVENT_NONE, 0};
    return event;
}
