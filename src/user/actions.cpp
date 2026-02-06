/*
 * OpenRemote EEZ Studio Actions Implementation
 * 
 * Implements actions declared in src/ui/actions.h.
 * This file is preserved across EEZ Studio code regeneration.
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

#include "../ui/actions.h"
#include "../ui/ui.h"
#include "../ui/screens.h"
#include "sleep_manager.h"
#include <Arduino.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Sleep action - called from EEZ Studio UI
 * 
 * This action can be triggered from EEZ Studio UI elements.
 * It shows the sleep screen and enters deep sleep.
 * 
 * Note: This is currently called from the sleep manager,
 * but can also be triggered from UI elements in EEZ Studio.
 */
void action_sleep_action(lv_event_t * e) {
    Serial.println("[ACTIONS] Sleep action triggered from UI");
    
    // Show sleep screen
    loadScreen(SCREEN_ID_SLEEP);
    
    // Give display time to update
    delay(500);
    
    // Enter deep sleep
    sleepManagerRequestSleep();
}

#ifdef __cplusplus
}
#endif
