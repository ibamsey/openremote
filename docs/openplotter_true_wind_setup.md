# OpenPlotter True Wind Setup

This guide documents the **working configuration** for true wind direction (TWD) and true wind speed (TWS) on OpenPlotter with the OpenRemote ESP32 display. It covers SignalK plugin settings, data paths, source-priority pitfalls, bench testing with **sksim**, and firmware bindings.

**Related docs:** [WiFi Client Guide](wifi_client_guide.md), [SignalK to Display Dataflow](design/signalk-to-display-dataflow.md), [OpenPlotter Scripts](../openplotter/README.md), [SOG Statistics Setup](openplotter_sog_statistics.md)

---

## Overview

OpenRemote does **not** compute true wind on the ESP32. The Pi runs **SignalK** with the **Derived Data** plugin (`signalk-derived-data`), which calculates TWD/TWS from apparent wind plus boat motion.

```mermaid
flowchart LR
  subgraph inputs [SignalK inputs]
    MWV["Wind NMEA MWV\nor sksim"]
    IMU["pypilot IMU\nheadingMagnetic"]
    GPS["GPS SOG/position\nor sksim"]
  end
  subgraph derived [Derived Data plugin]
    HDG["heading +\nmagneticVariation"]
    GW["groundWind"]
  end
  subgraph outputs [SignalK outputs]
    AWA["environment.wind.angleApparent"]
    AWS["environment.wind.speedApparent"]
    TWD["environment.wind.directionTrue"]
    TWS["environment.wind.speedOverGround"]
  end
  subgraph esp [OpenRemote ESP32]
    W["Wind widget\nAWA / TWD / AWS / TWS"]
  end
  MWV --> AWA
  MWV --> AWS
  IMU --> HDG
  GPS --> GW
  HDG --> GW
  AWA --> GW
  AWS --> GW
  GW --> TWD
  GW --> TWS
  AWA --> W
  AWS --> W
  TWD --> W
  TWS --> W
```

### Why `groundWind` (not `angleTrueWater`)

This project uses **GPS speed over ground (SOG)** and a **pypilot IMU** for heading. There is no speed-through-water (paddle wheel) sensor.

| Calculator | Enabled when | Inputs | TWS output path |
|------------|--------------|--------|-----------------|
| **`groundWind`** | No STW sensor (this project) | SOG + headingTrue + AWA + AWS | `environment.wind.speedOverGround` |
| **`angleTrueWater` + `directionTrue`** | Paddle wheel / STW available | STW + AWA + AWS + headingTrue | `environment.wind.speedTrue` |

---

## OpenPlotter SignalK plugin configuration

### Install plugin

In SignalK Admin → **App Store**, install **`signalk-derived-data`** (package name). Config file on disk:

`/home/pi/.signalk/plugin-config-data/derived-data.json`

Plugin ID in the admin UI and API is **`derived-data`** (not `signalk-derived-data`).

Direct config URL:

`http://<pi-ip>:3000/admin/#/server/plugins/derived-data`

### Required Derived Data settings

In **Server → Plugin Config → Derived Data**, enable:

| Group | Option | Purpose |
|-------|--------|---------|
| **Heading** | `heading` | `headingMagnetic` (pypilot) + variation → `navigation.headingTrue` |
| **Heading** | `magneticVariation` | WMM variation from GPS position when RMC does not provide it |
| **Wind** | `groundWind` | SOG + headingTrue + AWA + AWS → TWD + TWS |

Ensure the plugin itself is **enabled** (top-level toggle).

### Settings to leave disabled

| Option | Reason |
|--------|--------|
| **`trueWind`** | Legacy key in old configs — **does nothing** in plugin v1.44.2 |
| **`angleTrueWater` / `directionTrue`** | Require `navigation.speedThroughWater` (paddle wheel) |
| **`CPA`** | Needs AIS + GPS fix; spams errors when position is null |
| **`setDrift`** | Needs speed-through-water |
| **`groundWindDirection`** | Deprecated; `groundWind` already sets `directionTrue` |

Example `derived-data.json` wind/heading section (May 2026):

```json
"heading": {
  "heading": true,
  "magneticVariation": true,
  "cog_true": false,
  "leeway": false,
  "leewayAngle": false,
  "kFactor": 12
},
"wind": {
  "groundWind": true,
  "angleTrueWater": false,
  "directionTrue": false,
  "directionMagnetic": false,
  "directionMagnetic2": false,
  "groundWindDirection": false,
  "windShift": false,
  "trueWind": false
}
```

After saving, restart SignalK or use **Submit** on the plugin config page (which reloads the plugin).

### Admin UI: login required

Read-only browsing is allowed without login (`allow_readonly: true`), but **saving plugin config requires admin login**.

1. Open `http://<pi-ip>:3000/admin/#/login`
2. Log in (user `ian` or your admin account)
3. Verify `http://<pi-ip>:3000/skServer/loginStatus` shows `"status":"loggedIn"`
4. **Server → Plugin Config → Derived Data** (not **Server → Settings**)

---

## SignalK data providers (serial)

Configured in `/home/pi/.signalk/settings.json`:

| Provider ID | Device | Baud | Purpose | Typical state |
|-------------|--------|------|---------|---------------|
| `wind` | `/dev/ttyOP_4` | 4800 | NMEA MWV → AWA/AWS | Enabled |
| `gps` | `/dev/ttyOP_5` | 9600 | GPS RMC/GGA | Disable when using sksim |
| `gps-ais` | `/dev/ttyOP_2` | 38400 | GPS/AIS combo | **Disable for clean sim** — null RMC can win over sksim SOG |

### Source priority pitfall

SignalK exposes one **active** value per path. If a real GPS provider keeps publishing **null** RMC sentences, it can block sksim SOG even when sksim has valid data in the `values` map.

**Symptoms:** `environment.wind.directionTrue` stays null; `$source` on `derived-data` with `"value": null`.

**Fix:** Disable unused GPS providers in **Server → Data Connections** while bench-testing, or ensure only one source updates `navigation.speedOverGround`.

### `navigation.headingTrue` source priority (critical)

Do **not** pin `navigation.headingTrue` to `gps-ais` / `gps` in `settings.json` → `sourcePriorities`. Those serial providers do not publish heading true; with `timeout: 0` on `gps-ais`, Derived Data never wins and **groundWind cannot run**.

**Symptoms:** API 404 on `navigation/headingTrue`; TWD/TWS never appear even with GPS fix and pypilot IMU.

**Fix on Pi:**

```bash
python3 /home/pi/fix-signalk-source-priorities.py
sudo systemctl restart signalk.service
python3 /home/pi/verify-true-wind.py
```

Repo reference: `openplotter/live-config/current/.../settings.json` should list source priorities for position/SOG/COG only — not `headingTrue`.

---

## Bench testing with sksim

For **apparent wind only** (AWA/AWS from real NMEA `$WIMWV`), use the [NASA Wind Simulator](../nasa-wind-simulator/README.md) on `ttyOP_4` instead of sksim. sksim remains the source for **SOG and heading** when testing derived true wind.

Install/enable the **sksim** plugin in SignalK App Store. It publishes:

| Path | Source | Notes |
|------|--------|-------|
| `environment.wind.angleApparent` | sksim | Apparent wind angle |
| `environment.wind.speedApparent` | sksim | Apparent wind speed |
| `navigation.speedOverGround` | sksim | Boat SOG |
| `navigation.headingTrue` | sksim | Sim heading |
| `navigation.position` | sksim | Sim position |

sksim does **not** replace derived true wind when `groundWind` is enabled — it supplies **inputs**. TWD/TWS should show `"$source": "derived-data"`.

### Verify on the Pi

```bash
# Apparent wind (simulator)
curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/angleApparent
curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent

# True wind (derived)
curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/directionTrue
curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedOverGround

# Check $source field in each response
```

Expected when working:

| Path | `$source` |
|------|-----------|
| `angleApparent`, `speedApparent` | `sksim` (or `wind` provider when live) |
| `directionTrue`, `environment.wind.speedOverGround` | `derived-data` |

---

## OpenRemote ESP32 firmware bindings

True wind display paths (see `src/user/signalk_bindings.cpp`, `src/signalk/signalk_client.cpp`):

| Display | SignalK path(s) | Notes |
|---------|-----------------|-------|
| AWA | `environment.wind.angleApparent` | Wind widget pointer |
| AWS | `environment.wind.speedApparent` | Default speed mode |
| TWD | `environment.wind.directionTrue` | Outer ring / derived |
| TWS | `environment.wind.speedTrue` **and** `environment.wind.speedOverGround` | Both map to `tws_knots`; `groundWind` publishes TWS on the second path |

Press the onboard button to toggle the wind widget between **AWS** and **TWS** mode.

Rebuild and flash after binding changes:

```bash
pio run -e esp32-s3-devkitc-1 -t upload
```

---

## Live boat configuration checklist

1. **Wind instrument** publishing MWV on `/dev/ttyOP_4` → verify `angleApparent` and `speedApparent` in Data Browser.
2. **GPS fix** → valid `navigation.speedOverGround` and `navigation.position`.
3. **pypilot IMU** → `navigation.headingMagnetic` (derived `heading` adds variation for `headingTrue`).
4. **Derived Data** → `heading`, `magneticVariation`, `groundWind` enabled; legacy `trueWind` off.
5. **ESP32** → connected to OpenPlotter WiFi; SignalK WebSocket receiving wind paths.
6. **Display** → toggle to TWS mode to confirm derived speed on `environment.wind.speedOverGround`.

### If you add a paddle wheel later

Switch Derived Data wind calculators:

- Enable **`angleTrueWater`** and **`directionTrue`**
- Disable **`groundWind`**
- TWS will appear on `environment.wind.speedTrue` (already subscribed on the ESP32)

---

## SSH access

| Network | SSH command |
|---------|-------------|
| OpenPlotter hotspot | `ssh pi@10.42.0.1` |
| Shared LAN (dev) | `ssh pi@<pi-lan-ip>` e.g. `ssh pi@10.0.2.106` |

Edit config directly:

```bash
nano /home/pi/.signalk/plugin-config-data/derived-data.json
sudo systemctl restart signalk.service
```

---

## Troubleshooting

| Symptom | Likely cause | Action |
|---------|--------------|--------|
| TWD/TWS null, `$source` derived-data | Missing SOG, AWA, or headingTrue | Check all four inputs in Data Browser |
| SOG null but sksim has value | Real GPS provider still enabled | Disable `gps` / `gps-ais` providers |
| TWS blank on ESP, TWD OK | Old firmware | Flash build with `speedOverGround` wind binding |
| Plugin config won't save | Not logged in | Login at `/admin/#/login`; check `loginStatus` |
| `trueWind` enabled but nothing happens | Legacy option | Use `groundWind` instead |
| headingTrue ~300° while sim says ~12° | pypilot IMU wins over sksim | Expected on live boat; disable derived `heading` only if sim-only testing |

---

## Change log (project)

| Date | Change |
|------|--------|
| 2026-05-25 | Documented `groundWind` + heading/magneticVariation Derived Data config |
| 2026-05-25 | Disabled CPA, setDrift, legacy `trueWind` in `derived-data.json` |
| 2026-05-25 | ESP: subscribe and bind `environment.wind.speedOverGround` for TWS (`groundWind` output) |
| 2026-05-25 | Verified end-to-end with sksim + disabled real GPS provider |
