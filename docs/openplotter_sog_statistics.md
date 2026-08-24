# OpenPlotter SOG MAX and AVG

This guide documents how **SOG MAX** and **SOG AVG** on the OpenRemote display get their data from OpenPlotter/SignalK, including the correct SignalK paths and a common pitfall that leaves both widgets stuck at `00.0`.

**Related docs:** [SignalK to Display Dataflow](design/signalk-to-display-dataflow.md), [EEZ Widget Binding Guide](eez_widget_binding_guide.md), [OpenPlotter True Wind Setup](openplotter_true_wind_setup.md)

---

## Overview

The Speed panel shows three SOG values:

| Display label | SignalK path | Source |
|---------------|--------------|--------|
| Main SOG | `navigation.speedOverGround` | GPS, sksim, or AIS |
| MAX | `navigation.speedPeriodMax` | `signalk-speed-wind-averaging` plugin |
| AVG | `navigation.speedPeriodAverage` | `signalk-speed-wind-averaging` plugin |

MAX and AVG are **rolling statistics** over a configurable period (default **20 seconds** on this boat). They update less often than instantaneous SOG.

```mermaid
flowchart LR
  SOG["navigation.speedOverGround\n(GPS / sksim)"]
  PLG["signalk-speed-wind-averaging\n20s window"]
  MAX["navigation.speedPeriodMax"]
  AVG["navigation.speedPeriodAverage"]
  ESP["ESP32 ui_sog_max / ui_sog_avg"]
  SOG --> PLG
  PLG --> MAX
  PLG --> AVG
  MAX --> ESP
  AVG --> ESP
```

---

## SignalK plugin: signalk-speed-wind-averaging

Install from SignalK **App Store** if not already present. Config file on the Pi:

`/home/pi/.signalk/plugin-config-data/signalk-speed-wind-averaging.json`

Example configuration (May 2026):

```json
{
  "configuration": {
    "speedPath": "navigation.speedOverGround",
    "windSpeedPath": "environment.wind.speedTrue",
    "averagingPeriod": 20,
    "speedDeltas": {
      "maxSpeedDeltaPath": "navigation.speedMax",
      "maxSpeedOverPeriodDeltaPath": "navigation.speedPeriodMax",
      "avgSpeedDeltaPath": "navigation.speedAverage",
      "avgPeriodSpeedDeltaPath": "navigation.speedPeriodAverage",
      "maxAvgPeriodSpeedDeltaPath": "navigation.speedMaxPeriodAverage"
    }
  },
  "enabled": true
}
```

Ensure the plugin is **enabled**. Input path `speedPath` must receive valid SOG (same source used for the main SOG display).

Admin URL (plugin ID may vary — check App Store installed plugins list):

`http://<pi-ip>:3000/admin/#/server/plugins/signalk-speed-wind-averaging`

---

## Correct paths vs wrong paths

The plugin config defines several **output path names**. On this installation, only the **period** paths are populated:

| Path | Exists on server? | Used by display? |
|------|-------------------|------------------|
| `navigation.speedPeriodMax` | Yes | **MAX widget** |
| `navigation.speedPeriodAverage` | Yes | **AVG widget** |
| `navigation.speedMax` | **No** (404) | Do not bind |
| `navigation.speedAverage` | **No** (404) | Do not bind |

Earlier firmware bound MAX/AVG to `navigation.speedMax` and `navigation.speedAverage`. Those paths never exist on the server, so the ESP32 never received data and the labels stayed at `00.0`.

**Fix (firmware):** bind to `navigation.speedPeriodMax` and `navigation.speedPeriodAverage` in `src/user/signalk_bindings.cpp`.

---

## ESP32 firmware bindings

| Binding | SignalK path | UI widget | Field |
|---------|--------------|-----------|-------|
| `nav_sog` | `navigation.speedOverGround` | `ui_sog` | `sog_knots` |
| `nav_sog_max` | `navigation.speedPeriodMax` | `ui_sog_max` | `sog_max_knots` |
| `nav_sog_avg` | `navigation.speedPeriodAverage` | `ui_sog_avg` | `sog_avg_knots` |

All three use m/s → knots conversion (`×1.94384`). Subscriptions are automatic from the metadata binding table.

---

## Verify on the Pi

```bash
# Instantaneous SOG
curl -s http://localhost:3000/signalk/v1/api/vessels/self/navigation/speedOverGround

# Period max / avg (should show signalk-speed-wind-averaging as $source)
curl -s http://localhost:3000/signalk/v1/api/vessels/self/navigation/speedPeriodMax
curl -s http://localhost:3000/signalk/v1/api/vessels/self/navigation/speedPeriodAverage

# These should 404 — do not use for display bindings
curl -s http://localhost:3000/signalk/v1/api/vessels/self/navigation/speedMax
curl -s http://localhost:3000/signalk/v1/api/vessels/self/navigation/speedAverage
```

Expected when working:

| Path | `$source` | Notes |
|------|-----------|-------|
| `speedOverGround` | `sksim`, GPS provider, etc. | Updates frequently |
| `speedPeriodMax` | `signalk-speed-wind-averaging` | Updates each averaging period |
| `speedPeriodAverage` | `signalk-speed-wind-averaging` | Updates each averaging period |

With sksim SOG ~2.9 m/s, MAX and AVG should read ~5.7 kts after the first 20-second window completes.

---

## Troubleshooting

| Symptom | Likely cause | Action |
|---------|--------------|--------|
| MAX/AVG stuck at `00.0`, main SOG OK | Wrong SignalK paths in firmware | Flash build with `speedPeriodMax` / `speedPeriodAverage` bindings |
| All three SOG values blank | No SOG source | Check `navigation.speedOverGround` in Data Browser; fix GPS/sksim source priority (see [True Wind Setup](openplotter_true_wind_setup.md)) |
| MAX/AVG null in API | Plugin disabled or no SOG input | Enable `signalk-speed-wind-averaging`; verify `speedPath` |
| MAX/AVG lag behind main SOG | Normal behaviour | Values update on `averagingPeriod` (default 20 s), not every SOG delta |

---

## Change log (project)

| Date | Change |
|------|--------|
| 2026-05-25 | Documented `signalk-speed-wind-averaging` and correct period paths |
| 2026-05-25 | Fixed ESP bindings: `speedPeriodMax` / `speedPeriodAverage` (was `speedMax` / `speedAverage`) |
| 2026-05-25 | Verified on OpenPlotter with sksim SOG ~5.7 kts MAX/AVG |
