/*
 * TikiRemote Sleep Manager
 * 
 * Handles deep sleep functionality for power saving.
 * Puts ESP32-S3 and E-Paper display into lowest power state.
 */

#ifndef SLEEP_MANAGER_H
#define SLEEP_MANAGER_H

#include <Arduino.h>
#include <esp_sleep.h>

#ifdef __cplusplus
extern "C" {
#endif

// ============================================================================
// Public API
// ============================================================================

/**
 * @brief Initialize sleep manager
 * 
 * Call this after button handler is initialized.
 */
void sleepManagerInit(void);

/**
 * @brief Request deep sleep
 * 
 * Initiates shutdown sequence and enters deep sleep.
 * This function does not return - device will wake via GPIO.
 */
void sleepManagerRequestSleep(void);

/**
 * @brief Check wake reason
 * 
 * Call this early in setup() to log why the device woke.
 * Useful for debugging and understanding wake sources.
 */
void sleepManagerCheckWakeReason(void);

#ifdef __cplusplus
}
#endif

#endif // SLEEP_MANAGER_H
