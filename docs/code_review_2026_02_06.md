# OpenRemote Code Review — 6 February 2026

**Scope:** All custom code (`src/user/`, `src/main.cpp`, `src/instrument_data.cpp`, `src/signalk/`, `src/wifi/`, `src/display/`, `include/`). Generated `src/ui/` files excluded.

**Priorities:** WiFi stability, correctness, dead code / bloat, maintainability. Only changes with clear benefits are suggested.

---

## Critical — Functional bugs or crash risks

### 1. `_checkConnectionHealth()` calls blocking `stop()`/`destroy()` on stale WebSocket client

**File:** `src/signalk/signalk_client.cpp`, lines 843–847

The `_handleReconnection()` function already has the correct fix — it abandons the `_ws_client` pointer without calling `stop()`/`destroy()` (documented workaround for ESP32 WebSocket blocking). However, `_checkConnectionHealth()` still calls both:

```cpp
esp_websocket_client_stop(_ws_client);
esp_websocket_client_destroy(_ws_client);
```

If the server is unreachable (the exact condition that triggers this code path), these calls can block indefinitely and cause a watchdog timeout — the same crash that was fixed in `_handleReconnection()`.

**Suggested fix:** Apply the same abandon-without-destroy pattern used in `_handleReconnection()`.

---

### 2. Duplicate `InstrumentData` processing — wasted CPU in the WiFi-critical data path

**Files:** `src/signalk/signalk_client.cpp` (`_updateInstrumentData`) and `src/instrument_data.cpp` (`instrumentDataHandleSignalK`)

Every incoming SignalK data point is processed twice into two separate `InstrumentData` structs:

| Path | Struct | Used by UI? |
|------|--------|-------------|
| `SignalKClient::_updateInstrumentData()` | `SignalKClient::_instrument_data` | **No** |
| `instrumentDataHandleSignalK()` (via callback) | `instrument_data.cpp::_instrument_data` | **Yes** |

The `SignalKClient::_instrument_data` is maintained but never read by the UI layer. It also has its own mutex acquisition per data point. This doubles the per-message processing cost in the WebSocket callback context — exactly the place where you've documented WiFi stability is most fragile.

Additionally, `SignalKClient::getInstrumentData()` and the `_cached_values` map are never called from application code, making them dead code paths.

**Suggested fix:** Remove `_updateInstrumentData()`, `_instrument_data`, `_cached_values`, `getValue()`, `getValueAsFloat()`, and `getInstrumentData()` from `SignalKClient`. The callback-driven path through `instrument_data.cpp` handles everything. This removes one `strcmp_P()` chain, one mutex acquisition, and one `std::map` insertion per data point.

---

### 3. SOG double-write and EEZ abstraction violation

**File:** `src/instrument_data.cpp`, lines 310–317

SOG is written to the UI widget twice every 500ms:
1. By the metadata binding system via `signalkBindingUpdateAllWidgets()` (using the getter abstraction)
2. By manual code using `objects.ui_sog` directly

The manual code also bypasses the widget getter abstraction layer, which violates the EEZ round-trip rule. If EEZ Studio renames the widget, the getter will be updated but this direct reference will break.

**Suggested fix:** Remove the manual SOG block (lines 308–317). The metadata binding system already handles SOG correctly.

---

## Important — Reliability and correctness

### 4. Three separate mutex acquisitions in `instrumentDataUpdateUI()`

**File:** `src/instrument_data.cpp`, lines 221, 275, 287

The UI update function acquires and releases the mutex three times in quick succession (datetime, voltage, wind/nav). Each has a 50ms timeout, so the worst case adds 150ms of blocking to the main loop on contention. More importantly, the data snapshots are inconsistent — wind data could update between the voltage and wind mutex acquisitions.

**Suggested fix:** Acquire the mutex once at the top, copy all needed data into locals, release the mutex, then update all widgets without holding the mutex. This is already the pattern used by `signalkBindingUpdateAllWidgets()`.

---

### 5. `SLEEP_HOLD_THRESHOLD_MS` config/doc mismatch

**File:** `include/config.h` line 95, `src/user/button_handler.cpp` line 279, `include/button_handler.h` line 47

`config.h` defines `SLEEP_HOLD_THRESHOLD_MS = 2000` (2 seconds). The serial log says "ENTER held for 4s" and the header comment says "Button held for sleep threshold (4 seconds)". The actual behaviour is 2 seconds. The stale comments could mislead future debugging.

**Suggested fix:** Update the log message and header comment to say "2s" (or change the threshold to 4000ms if 4 seconds was the intent).

---

### 6. Phase label inconsistency in `main.cpp`

**File:** `src/main.cpp`

The file header comment says "Phase 7: Extended Instrument Display" but the serial banner at line 343 says "Phase 6: Marine Instrument UI".

**Suggested fix:** Align both to the current phase number.

---

## Moderate — Dead code and bloat reduction

### 7. Three duplicate sets of unit conversion utilities

**Files:** `include/instrument_data.h` (`MarineUnits`), `include/signalk_client.h` (`MarineDataUtils`), `src/user/signalk_conversions.cpp` (standalone functions)

All three define `msToKnots()`, `radToDegrees()`, and `normalizeAngle()` with identical logic. `wind_widget.c` also has its own `normalize_angle()`.

| Location | Used by |
|----------|---------|
| `MarineUnits` | `instrument_data.cpp` |
| `MarineDataUtils` | `signalk_client.cpp` |
| `signalk_conversions.cpp` | Metadata binding system |
| `wind_widget.c::normalize_angle` | Wind widget (C file) |

**Suggested fix:** Consolidate to one source. Keep `MarineUnits` in `instrument_data.h` as the canonical set. Have `signalk_conversions.cpp` delegate to it. Remove `MarineDataUtils` from `signalk_client.h` (requires updating the references in `signalk_client.cpp` to use `MarineUnits::` instead). The `wind_widget.c` copy is acceptable since it's a C file and the inline functions live in C++ headers.

---

### 8. `SignalKClient::_cached_values` (`std::map`) — unused memory allocation

**File:** `src/signalk/signalk_client.cpp`

The `_cached_values` std::map stores every received SignalK path + value. It's populated on every data point but never read by application code (`getValue()` and `getValueAsFloat()` have no callers). Each map entry allocates heap memory for two `String` objects plus the map node overhead.

This is a subset of issue #2 above. If `_updateInstrumentData()` is removed, `_storeValue()` and `_cached_values` can also go. This would meaningfully reduce per-message heap churn.

---

### 9. Leftover backup files

**Files:** `src/main.cpp.phase1_backup`, `src/main.cpp.phase2_working`

These are development leftovers. They're excluded from the build by PlatformIO's source filter but they add noise to the project tree.

**Suggested fix:** Delete both files (they're in git history if needed).

---

### 10. `lv_conf.h` — many unused LVGL widgets enabled

**File:** `include/lv_conf.h`

The following LVGL widgets are compiled but not used anywhere in the project:

`LV_USE_ANIMIMG`, `LV_USE_BAR`, `LV_USE_BUTTONMATRIX`, `LV_USE_CALENDAR`, `LV_USE_CANVAS`, `LV_USE_CHART`, `LV_USE_CHECKBOX`, `LV_USE_DROPDOWN`, `LV_USE_IMAGEBUTTON`, `LV_USE_KEYBOARD`, `LV_USE_LED`, `LV_USE_LIST`, `LV_USE_MENU`, `LV_USE_MSGBOX`, `LV_USE_ROLLER`, `LV_USE_SLIDER`, `LV_USE_SPAN`, `LV_USE_SPINBOX`, `LV_USE_SPINNER`, `LV_USE_SWITCH`, `LV_USE_TEXTAREA`, `LV_USE_TABLE`, `LV_USE_TABVIEW`, `LV_USE_TILEVIEW`, `LV_USE_WIN`

Each adds to flash usage. On a constrained ESP32-S3 this matters.

**Caveat:** EEZ Studio may reference some of these internally. Before disabling, check the EEZ project file for widget types used. The safe candidates to disable are those that are clearly never on any screen (e.g., Calendar, Chart, Keyboard).

**Suggested approach:** Disable in batches, verify build + UI after each batch.

---

### 11. `wind_widget_data_t` has unused `pointer_obj` field

**File:** `src/user/wind_widget.c`, line 81

The `pointer_obj` field is allocated but never set or read. The comment says "Unused, kept for potential future use."

**Suggested fix:** Remove it. It can always be added back when needed.

---

## Low priority — Minor improvements

### 12. Debug logging volume

Multiple `Serial.printf` calls run unconditionally in the main loop hot path:
- Button state debug every 5s (`main.cpp` line 401)
- Voltage scale debug every 5s (`instrument_data.cpp` line 278)
- Datetime state debug every 30s (`instrument_data.cpp` line 226)
- Instrument summary every 5s (`instrument_data.cpp` line 332)
- WiFi status every 10s (`wifi_manager.cpp` line 432)
- SignalK health every 60s (`signalk_client.cpp` line 821)

Each `Serial.printf` blocks for the UART transmission time (~1ms per 100 chars at 115200 baud). Combined, these contribute non-trivial CPU load to the main loop.

**Suggested approach:** Guard development-only logs behind `DEBUG_*` flags. The WiFi and SignalK health logs are valuable in production; the button state polling and verbose instrument summaries are not.

---

### 13. `attemptConnection()` blocks the main loop for up to 15 seconds

**File:** `src/wifi/wifi_manager.cpp`, `attemptConnection()`

During reconnection (called from `handleReconnection()` → `loop()`), the busy-wait loop blocks the entire main loop for up to `WIFI_CONNECT_TIMEOUT_MS` (15s). During this time: no button handling, no LVGL updates, no SignalK processing.

This is a known trade-off (documented in the ADR) and the current design is functional. Noting it here only because if button responsiveness during reconnection becomes important, this would need to be made non-blocking.

---

### 14. `BootConsole` uses `String` heap allocations during boot

**File:** `src/user/boot_console.cpp`

`_lines[]`, `_title`, and `_status` are all Arduino `String` objects. During boot — when memory is most constrained and WiFi is starting — these perform heap allocations. The risk is low (strings are short, used briefly) but a `char[]` buffer approach would be more deterministic.

Not worth changing unless memory pressure issues arise during boot.

---

## Summary

| # | Severity | Description | Files |
|---|----------|-------------|-------|
| 1 | **Critical** | `_checkConnectionHealth()` calls blocking stop/destroy | `signalk_client.cpp` |
| 2 | **Critical** | Duplicate InstrumentData processing, dead code in WebSocket callback | `signalk_client.cpp` |
| 3 | **Critical** | SOG double-write + direct `objects.` access | `instrument_data.cpp` |
| 4 | **Important** | Triple mutex acquisition in UI update | `instrument_data.cpp` |
| 5 | **Important** | Sleep threshold comment/log mismatch (2s vs 4s) | `config.h`, `button_handler.cpp` |
| 6 | **Important** | Phase label mismatch | `main.cpp` |
| 7 | **Moderate** | Three duplicate conversion utility sets | `instrument_data.h`, `signalk_client.h`, `signalk_conversions.cpp` |
| 8 | **Moderate** | `_cached_values` std::map never read | `signalk_client.cpp` |
| 9 | **Moderate** | Leftover backup files | `src/main.cpp.*` |
| 10 | **Moderate** | Many unused LVGL widgets compiled in | `lv_conf.h` |
| 11 | **Moderate** | Unused `pointer_obj` field | `wind_widget.c` |
| 12 | **Low** | Verbose unconditional debug logging | Multiple |
| 13 | **Low** | 15s blocking reconnection (known trade-off) | `wifi_manager.cpp` |
| 14 | **Low** | String heap allocs in boot console | `boot_console.cpp` |
| | | **Widget Binding Guide Alignment** | |
| 15 | **Important** | Missing `widget_getters.h` — hidden step causes compile error | `signalk_bindings.cpp` |
| 16 | **Moderate** | Battery voltage + datetime special cases undocumented in guide | `instrument_data.cpp`, guide |
| 17 | **Low** | Wind data pre-processing duplicates conversion (harmless) | `instrument_data.cpp` |
| 18 | **Important** | SOG double-write contradicts guide data flow (extends #3) | `instrument_data.cpp`, guide |

---

## EEZ Widget Binding Guide Alignment

Checked the code against `docs/eez_widget_binding_guide.md` to ensure adding new widgets is straightforward. The metadata system and macros are sound, but there are friction points and undocumented gaps that would trip up someone following the guide.

### 15. Missing `widget_getters.h` header — undocumented step when adding widgets

**Files:** `src/user/signalk_bindings.cpp` (lines 21–28), `src/instrument_data.cpp` (lines 236–237)

There is no header file for widget getter declarations. Instead, `extern` declarations are scattered manually:
- `signalk_bindings.cpp` has 8 manual `extern lv_obj_t* get_widget_ui_xxx(void);` declarations
- `instrument_data.cpp` has 2 inline `extern` declarations for datetime widgets

The `BINDING_ENTRY` macro expands to reference `get_widget_##widget_name`, which requires a visible declaration. **Someone following the guide would hit a compile error** because the guide says to add the getter in `widget_getters.cpp` and the binding entry in `signalk_bindings.cpp`, but never mentions adding the `extern` forward declaration in `signalk_bindings.cpp`.

Similarly, if a new conversion function is added to `signalk_conversions.cpp`, its `extern` must also be added manually to `signalk_bindings.cpp`.

**Suggested fix:** Create `include/user/widget_getters.h` and `include/user/signalk_conversions.h` headers that declare all getters and conversion functions. Include these from `signalk_bindings.cpp`. New widgets then just need the function definition — no manual extern required. Update the guide's checklist to remove this hidden step (or note it until the headers exist).

---

### 16. Battery voltage and datetime cannot use the binding system — not documented

**Files:** `src/instrument_data.cpp` (lines 101–105, 145–188, 274–285)

The guide presents the metadata binding system as the universal pattern for adding SignalK data to the UI. However, two current data types require manual handling and fall outside the binding system entirely:

| Data | Why manual | Code location |
|------|-----------|---------------|
| **Battery voltage** | Path uses wildcard matching (`electrical.batteries.*.voltage`) — the binding system only supports exact path matches | `instrumentDataHandleSignalK()` + `instrumentDataUpdateUI()` |
| **Datetime** | Value is a string, not a float — the binding system only handles `float` conversions | `instrumentDataHandleDateTime()` + `instrumentDataUpdateUI()` |

A developer trying to add a string-based SignalK value or a wildcard-matched path would find no guidance in the binding guide and would have to discover the manual patterns by reading `instrument_data.cpp`.

**Suggested fix:** Add a "Limitations & Special Cases" section to the binding guide explaining when manual handling is needed and pointing to `instrument_data.cpp` as the pattern to follow. No code change required.

---

### 17. Wind data has a hidden pre-processing step that duplicates conversion logic

**File:** `src/instrument_data.cpp` (lines 63–74)

Wind angles (`awa_degrees`, `twd_degrees`) are converted and stored **before** the metadata binding system runs (lines 63–74), then the metadata binding system also converts and stores them (via `signalkBindingHandleData()`). The binding entries for wind use `get_widget_null` so the metadata system stores values but doesn't update any widget.

This means `awa_degrees` and `twd_degrees` are converted twice per incoming data point — once manually and once by the binding system. The manual conversion is needed because the custom wind widget reads `_instrument_data.awa_degrees` / `twd_degrees` directly. The binding system's `INIT_BINDING_WIRING_ELSEIF_NO_STORAGE` for these paths means the binding doesn't write to storage, but it still runs the conversion and angle normalization.

The wind binding entries for angle paths currently have `storage_ptr = nullptr` (via `INIT_BINDING_WIRING_ELSEIF_NO_STORAGE`), which means `signalkBindingHandleData()` converts the value but discards it. This is harmless but wasteful.

**Suggested fix:** Either:
- (a) Remove the wind angle entries from the binding table and handle subscription for these paths manually. This eliminates the wasted conversion but loses the nice property that all subscriptions come from one table.
- (b) Document the wind pattern in the binding guide as a "hybrid" example for custom widgets. This is the simpler option if the CPU cost is negligible (it likely is — this runs once per data point, not per frame).

Option (b) is recommended — just add a note to the guide.

---

### 18. SOG double-write contradicts the guide's data flow (extends Review #3)

The binding guide's "Architecture Notes → Data Flow" diagram shows a clean single path: SignalK → metadata binding → InstrumentData → `signalkBindingUpdateAllWidgets()` → widget. But `instrument_data.cpp` lines 310–317 also manually write to `objects.ui_sog` using `lv_label_set_text()` with a different format string (`"%4.1f"` vs the binding's `"%.1f"`).

This means a developer following the guide who adds a new navigation widget might see their binding-system update being overwritten by a manual write, with no obvious explanation. The review already calls this out as item #3.

**Impact on the guide:** If item #3 is fixed (remove the manual SOG block), the guide's data flow diagram becomes accurate for all current widgets. Until then, the guide is misleading about SOG.

---

### Guide accuracy summary

| Guide claim | Code reality | Status |
|-------------|-------------|--------|
| ~7-10 lines to add a widget (with macros) | Accurate for float-valued, exact-path bindings | ✅ |
| Subscriptions are automatic from metadata table | Confirmed in `signalk_client.cpp` `begin()` | ✅ |
| UI updates are automatic via `signalkBindingUpdateAllWidgets()` | Confirmed, works correctly | ✅ |
| `BINDING_ENTRY` macro in `signalk_bindings.cpp` is sufficient | **Missing:** also need `extern` declaration for the getter | ❌ |
| Widget getter in `widget_getters.cpp` is the only step for getters | **Missing:** also need `extern` in `signalk_bindings.cpp` | ❌ |
| All data flows through the binding system | **Exceptions:** battery voltage (wildcard), datetime (string), wind angles (manual pre-processing), SOG (manual double-write) | ⚠️ |
| Format strings and unit suffixes are consistent | SOG has `"%4.1f"` in manual code vs `"%.1f"` in binding | ⚠️ |
| `InstrumentData::reset()` location (`signalk_client.cpp`) | Correct but non-obvious — struct in `signalk_client.h`, impl in `signalk_client.cpp`, usage in `instrument_data.cpp` | ⚠️ |

---

## Things that are well done

- **WiFi-first boot strategy** is solid. Deferring display/LVGL init until WiFi is up avoids the timing conflicts documented in the ADRs.
- **Metadata binding system** (PROGMEM tables, pointer offset math, macro helpers) is a clean solution that genuinely reduces boilerplate and respects the EEZ round-trip constraint.
- **Deferred UI updates** (flag + main-loop processing) correctly addresses LVGL's thread-safety requirements without adding RTOS complexity.
- **Wind widget** is well-structured custom LVGL drawing code with good coordinate system documentation.
- **GPIO interrupt button handler** with FreeRTOS queue is the right approach for capturing presses during display refreshes.
- **Boot console** using GxEPD2 directly is a pragmatic way to provide feedback without loading LVGL.
- **Widget getter abstraction** provides a clean seam between EEZ-generated and custom code.
