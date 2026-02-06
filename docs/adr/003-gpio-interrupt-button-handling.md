# ADR-003: GPIO Interrupt Button Handling

**Status:** Accepted  
**Date:** 2026-02-05  
**Deciders:** Ian  
**Phase:** Phase 7+

## Context

The OpenRemote uses three physical buttons (UP, DOWN, ENTER) on GPIO 4, 5, and 6 for navigation and deep sleep control. The original implementation used polling in the main loop:

1. **Polling latency** - `buttonHandlerLoop()` runs in the main `loop()`, which is delayed by:
   - E-Paper display refresh (slow, blocking SPI operations)
   - LVGL rendering (can take 10-50ms per frame)
   - WiFi/WebSocket processing
   - `delay(10)` at end of main loop
2. **Poor responsiveness** - TWS/AWS toggle and Sleep mode (4-second hold) feel sluggish
3. **Missed events** - Fast button presses during display refresh can be missed entirely

### System Constraints

- **LVGL is not thread-safe** - must only be called from the main loop task
- **WiFi runs in a separate FreeRTOS task** - cannot be blocked
- **WebSocket callbacks run in WiFi task context** - no LVGL calls allowed
- **E-Paper display refresh is slow** - 300ms+ blocking SPI operations

## Decision

### Replace polling with GPIO interrupts using FreeRTOS queue for ISR-to-task communication

The ISR captures the raw GPIO event (pin + timestamp) with minimal work, then posts to a FreeRTOS queue. The main loop drains the queue and performs debouncing, event classification, and callback dispatch in normal task context.

### Architecture

```
GPIO Pin Change
      |
      v
ISR (IRAM_ATTR)           ← Runs in interrupt context
  - Read pin state         ← ~1 microsecond
  - Post to FreeRTOS queue ← xQueueSendFromISR()
      |
      v
FreeRTOS Queue             ← Thread-safe buffer (16 events)
      |
      v
buttonHandlerLoop()        ← Runs in main loop (task context)
  - Drain queue
  - Software debounce (50ms)
  - Event classification (PRESSED, RELEASED, HELD, REPEAT, SLEEP_REQUEST)
  - Fire callback → onButtonEvent()
      |
      v
LVGL / Display / WiFi      ← Safe: all in same task context
```

### Key Design Decisions

1. **ISR does minimal work** - Only reads pin state and posts to queue. No Serial output, no debouncing, no LVGL calls.

2. **Debouncing remains in main loop** - Software debounce in task context, same 50ms threshold. The ISR may fire multiple times for a single press (contact bounce), but the queue absorbs these and debouncing filters them.

3. **FreeRTOS queue as communication channel** - `xQueueSendFromISR()` is ISR-safe and provides backpressure (drops events if queue full, which is acceptable for button bounce).

4. **IRAM_ATTR on ISR** - Required for ESP32 GPIO ISR handlers to run from internal RAM (not flash), preventing cache-miss crashes.

5. **Callback invocation in main loop** - All LVGL calls, display updates, and sleep requests happen in the main loop task, maintaining thread safety.

6. **GPIO_INTR_ANYEDGE** - Interrupts fire on both press and release edges, capturing the full button lifecycle.

## Alternatives Considered

### A. Keep Polling, Reduce Main Loop Delays

**Rejected because:**
- Cannot eliminate display refresh blocking (hardware limitation)
- Would require restructuring the entire main loop
- Still misses events during long blocking operations

### B. Dedicated FreeRTOS Task for Buttons

**Rejected because:**
- Over-engineering for 3 buttons
- Adds task synchronization complexity
- Still needs queue/mutex to communicate with LVGL main loop
- Higher memory overhead (task stack)

### C. FreeRTOS Task Notifications Instead of Queue

**Rejected because:**
- Can only notify one task
- Less flexible than queue (no data payload)
- Would require separate notification per button

## Consequences

### Positive

- **Instant detection** - GPIO changes captured in microseconds regardless of main loop state
- **No missed events** - Press during display refresh is queued and processed afterward
- **Same thread safety** - LVGL/display/WiFi calls remain in main loop
- **Backward compatible** - Same public API (`buttonHandlerInit`, `buttonHandlerLoop`, callbacks)
- **Low overhead** - ISR is ~10 instructions, queue operations are O(1)

### Negative

- **Slightly more complex code** - ISR + queue vs simple `digitalRead()` polling
- **Queue overflow possible** - If main loop is blocked for very long, oldest events are dropped (acceptable for button bounce)
- **Debounce still limited by loop rate** - Debounce timing is still tied to `buttonHandlerLoop()` call frequency, though events are never lost

### Neutral

- **Memory usage** - Queue adds ~256 bytes (16 events x 16 bytes each)
- **CPU usage** - ISR overhead is negligible; main loop processing is similar

## Implementation

**Files modified:**
- [`include/button_handler.h`](../../include/button_handler.h) - No public API changes
- [`src/user/button_handler.cpp`](../../src/user/button_handler.cpp) - ISR, queue, revised init and loop

**Key Configuration:**
```cpp
// Queue depth for ISR-to-task communication
#define BUTTON_QUEUE_SIZE 16

// Debounce remains at 50ms (software, in task context)
#define DEBOUNCE_MS 50
```

## References

- [ESP-IDF GPIO ISR Documentation](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s3/api-reference/peripherals/gpio.html)
- [FreeRTOS Queue from ISR](https://www.freertos.org/a00119.html)
- ADR-001: WiFi Connection Strategy (WiFi timing constraints)
