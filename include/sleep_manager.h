/*
 * OpenRemote Sleep Manager
 * 
 * Handles deep sleep functionality for power saving.
 * Puts ESP32-S3 and E-Paper display into lowest power state.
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
