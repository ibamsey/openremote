# DateTime Display Troubleshooting Guide

This document explains how datetime is handled in TikiRemote and how to troubleshoot issues where the time display freezes while other UI elements continue updating.

## Overview

DateTime is handled separately from numeric SignalK data because:

1. SignalK sends datetime as an **ISO 8601 string**, not a numeric value
2. Timezone conversion (UTC → BST) requires string parsing
3. The UI displays formatted time/date strings, not raw values

## Data Flow

```
SignalK Server
      │
      ▼ "navigation.datetime" (ISO 8601 string)
SignalKClient::_storeStringValue()
      │
      ▼ callback invocation
main.cpp::onSignalKData()
      │
      ▼ routes to datetime handler
instrument_data.cpp::instrumentDataHandleDateTime()
      │
      ▼ parses and converts timezone
datetime_utils.cpp::parseAndFormatUTC()
      │
      ▼ stores formatted strings
_instrument_data.time_string / date_string
      │
      ▼ periodic UI update (every 500ms)
instrument_data.cpp::instrumentDataUpdateUI()
      │
      ▼ LVGL label update
lv_label_set_text(ui_time, ...) / lv_label_set_text(ui_date, ...)
```

## Input/Output Formats

| Stage | Format | Example |
|-------|--------|---------|
| SignalK Input | ISO 8601 UTC | `"2026-01-26T18:30:00.000Z"` |
| Parsed Time | `HH:MM` (BST) | `"19:30"` |
| Parsed Date | `Ddd DD:MM:YY` | `"Mon 26:01:26"` |

## Troubleshooting Time Display Freezes

If the time display stops updating while other UI elements (wind, speed, etc.) continue working, check the serial logs for these messages:

### Log Messages and Their Meanings

| Log Message | Meaning | Action |
|-------------|---------|--------|
| `[DATETIME] ERROR: Failed to acquire mutex` | Mutex contention in `instrumentDataHandleDateTime()` | Investigate what is holding the mutex for too long |
| `[DATETIME] ERROR: UI mutex timeout` | Mutex contention in `instrumentDataUpdateUI()` | Same as above |
| `[DATETIME] Parse failed for: '...'` | Malformed timestamp received | Check SignalK server datetime format |
| `[SIGNALK] String mutex timeout for path: navigation.datetime` | SignalK client mutex contention | Check for heavy operations in main loop |
| `[DATETIME] State: valid=false` | Datetime parsing consistently failing | Check `parseAndFormatUTC()` logic |
| `[DATETIME] WARNING: time_widget is NULL!` | EEZ UI widget not found | Verify `ui_time` exists in EEZ project |
| `[DATETIME] WARNING: date_widget is NULL!` | EEZ UI widget not found | Verify `ui_date` exists in EEZ project |

### Periodic Debug Log

Every 30 seconds, the system logs the current datetime state:

```
[DATETIME] State: valid=true, time='19:30', date='Mon 26:01:26'
```

**Diagnosis:**
- If time is frozen on display but this log shows **updating values** → Problem is in UI update (widget NULL, LVGL issue)
- If this log shows **stale/unchanging values** → Problem is in parsing or storage (mutex timeout, parse failure)

## Common Causes

### 1. Mutex Timeout (Most Common)

The datetime handling uses mutexes for thread safety. If another operation holds the mutex too long, the datetime update is skipped.

**Symptoms:**
- `[DATETIME] ERROR: Failed to acquire mutex` in logs
- Time freezes, other data continues updating

**Causes:**
- Heavy processing in the main loop blocking mutex release
- Long-running SignalK binding updates
- Display refresh taking too long

### 2. Parse Failure

The ISO 8601 parser expects a specific format. Malformed strings will fail silently (with rate-limited logging).

**Symptoms:**
- `[DATETIME] Parse failed for: '...'` in logs
- `[DATETIME] State: valid=false` in periodic logs

**Causes:**
- SignalK sending non-standard datetime format
- Network corruption causing partial string
- Empty string received

**Expected Format:**
```
2026-01-26T18:30:00.000Z
YYYY-MM-DDTHH:MM:SS[.SSS]Z
```

### 3. Widget Not Found

If the EEZ Studio UI doesn't have the time/date widgets, or they have wrong names, the update will silently fail.

**Symptoms:**
- `[DATETIME] WARNING: time_widget is NULL!` in logs (logged once)
- Time never updates from initial value

**Fix:**
- Verify `ui_time` and `ui_date` labels exist in EEZ Studio project
- Check widget getter functions in `widget_getters.cpp`

## Code Locations

| File | Function | Purpose |
|------|----------|---------|
| `src/signalk/signalk_client.cpp` | `_storeStringValue()` | Caches string values, triggers callback |
| `src/main.cpp` | `onSignalKData()` | Routes datetime to handler |
| `src/instrument_data.cpp` | `instrumentDataHandleDateTime()` | Parses and stores datetime |
| `src/instrument_data.cpp` | `instrumentDataUpdateUI()` | Updates LVGL labels |
| `src/user/datetime_utils.cpp` | `parseAndFormatUTC()` | ISO 8601 parsing, UTC→BST conversion |
| `src/user/widget_getters.cpp` | `get_widget_ui_time()` | Returns time widget pointer |
| `src/user/widget_getters.cpp` | `get_widget_ui_date()` | Returns date widget pointer |

## Debugging Steps

1. **Enable Serial Monitor** at 115200 baud
2. **Look for `[SK] navigation.datetime`** - confirms data is being received
3. **Check periodic `[DATETIME] State:` log** - shows stored values
4. **Look for error messages** listed above
5. **If no errors but time frozen** - check if widget getters return valid pointers

## Thread Safety Notes

The datetime handling involves multiple mutex acquisitions:

1. `SignalKClient::_data_mutex` - protects cached values
2. `_data_mutex` (instrument_data) - protects `InstrumentData` struct

If either mutex is held too long (>100ms for storage, >50ms for UI), the datetime update is skipped to prevent blocking other operations. This is intentional to maintain system responsiveness, but can cause time display to freeze under heavy load.
