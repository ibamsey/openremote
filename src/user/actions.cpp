/*
 * EEZ Studio Actions Implementation
 * 
 * Implements actions declared in src/ui/actions.h.
 * This file is preserved across EEZ Studio code regeneration.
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
