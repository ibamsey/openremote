# WiFi Client Configuration Guide

**Version:** 1.2  
**Date:** 2026-02-06  
**Status:** Active

## Overview

The ESP32-S3 connects to an OpenPlotter WiFi access point to communicate with the SignalK server. This document covers configuration, connection behavior, and **critical timing considerations** for client-side code that affects WiFi stability.

---

## Quick Reference

| Setting | Value |
|---------|-------|
| Target SSID | `OpenPlotter` |
| Target Password | `12345678` |
| SignalK Host | `10.42.0.1` |
| SignalK Port | `3000` |
| WiFi Band | 2.4 GHz only |
| Connection Timeout | 15 seconds |
| Reconnect Attempts | 5 (with exponential backoff) |

---

## ESP32 WiFi Limitations

| Limitation | Details |
|------------|---------|
| **Frequency** | 2.4 GHz only — 5 GHz not supported |
| **Standards** | 802.11 b/g/n |
| **Security** | WPA2-PSK (CCMP) recommended |
| **Channel Width** | 20 MHz preferred |
| **Max TX Power** | 19.5 dBm |

---

## OpenPlotter Access Point Configuration

### Required Settings

| Setting | Value | Notes |
|---------|-------|-------|
| Band | 2.4 GHz | **Required** — ESP32 doesn't support 5 GHz |
| Channel | Fixed (1, 6, or 11) | Avoid auto-channel |
| Bandwidth | 20 MHz | Narrower is more compatible |
| SSID | Visible (broadcast) | Hidden SSIDs require extra config |
| Security | WPA2-PSK | Most reliable for ESP32 |

### Recommended mode: single AP (no concurrent AP + STA)

For this project we do **not** require concurrent WiFi AP + STA mode on the Pi. Running concurrent mode on the Raspberry Pi Broadcom WiFi stack (`brcmfmac` / BCM43455) has shown intermittent failures (e.g. `brcmf_cfg80211_stop_ap: setting AP mode failed -52`).

**Recommended setup**:
- Pi runs the `OpenPlotter` hotspot on **`wlan1`** (USB adapter) for ESP32 connectivity
- Built-in WiFi (`wlan0`) can be used for STA mode (internet access) without conflicts
- Laptop + ESP32 both join the `OpenPlotter` hotspot
- SSH works over the hotspot network (Pi at `10.42.0.1`)

### Critical: verify the AP is actually running on the configured channel

We hit a failure mode where the AP’s configured channel did not match the channel it was actually operating on. With an ESP32 this can look like:

- The ESP32 scan sees the SSID (sometimes reporting an unexpected channel)
- Connection attempts repeatedly fail (`STA_DISCONNECTED`)

**Rule**: keep the AP on a **fixed** channel and verify the running channel matches the configuration.

Verify on the OpenPlotter Pi:

```bash
nmcli connection show "OpenPlotter-Hotspot" | grep -E "ssid|band|channel"
nmcli device status
```

### OpenPlotter AP setup scripts (NOT part of OpenPlotter)

This project relies on helper scripts that are **not shipped with OpenPlotter**. They exist to make the ESP32 compatibility settings reproducible on new OpenPlotter installations.

Scripts in this repo:

- `openplotter/esp32-ap-config.sh` (enforces baseline settings; includes fixed channel)
- `openplotter/esp32-ap-restore.sh`
- `openplotter/esp32-ap-startup.sh`
- `openplotter/wifi_audit.sh`
- `openplotter/wifi_debug.sh`

#### Deploying scripts to a new OpenPlotter install

From your dev machine (connect to the `OpenPlotter` hotspot, or use the Pi's LAN IP — for initial setup):

```bash
scp openplotter/*.sh pi@10.42.0.1:/home/pi/
ssh pi@10.42.0.1 "chmod +x /home/pi/*.sh"
ssh pi@10.42.0.1 "sudo /home/pi/esp32-ap-config.sh"
```

#### Verifying after running the script

On the Pi:

```bash
nmcli connection show "OpenPlotter-Hotspot" | grep -E "ssid|band|channel|pmf|proto|pairwise|group|auth-alg"
nmcli device status
```

You should see the same channel reported by NetworkManager and by `iw`. Project baseline is **channel 1**.

#### If settings change after reinstall / hotspot recreation

OpenPlotter’s `openplotterSettings` helper (`ap.py`) can create the hotspot connection file, but it **does not set a channel**. If the hotspot is recreated, you may lose the fixed-channel setting and reintroduce instability.

If that happens:
- Re-run `sudo /home/pi/esp32-ap-config.sh`, or
- Manually set the channel:

```bash
sudo nmcli connection modify "OpenPlotter-Hotspot" 802-11-wireless.channel 1
sudo nmcli connection down "OpenPlotter-Hotspot"
sudo nmcli connection up "OpenPlotter-Hotspot"
```

### NetworkManager (nmcli) Configuration

```bash
# View current AP settings
nmcli connection show "OpenPlotter-Hotspot"

# Recommended security settings
wifi-sec.key-mgmt = wpa-psk
wifi-sec.proto = rsn          # WPA2
wifi-sec.pairwise = ccmp      # AES encryption
wifi-sec.group = ccmp         # AES for broadcast
wifi-sec.auth-alg = open
```

### Settings to Avoid

| Setting | Reason |
|---------|--------|
| WPA3-SAE | Inconsistent ESP32 support |
| WPA/WPA2 mixed mode | Compatibility issues |
| TKIP cipher | Legacy, less reliable |
| PMF/802.11w required | May block ESP32 connection |
| 802.11r (Fast Transition) | Not supported by ESP32 |
| 802.11k/v | Not supported by ESP32 |
| Band steering | ESP32 can't use 5 GHz anyway |
| Client isolation | Blocks device-to-device communication |
| DFS channels | May cause disconnections |

---

## ESP32 Client Configuration

The following settings are applied in `WiFiManager::configure()`:

```cpp
WiFi.disconnect(true, true);              // Clear NVS (stale credentials)
delay(500);
WiFi.mode(WIFI_OFF);                      // Full radio reset
delay(1000);

WiFi.mode(WIFI_STA);                      // Station mode only
WiFi.setSleep(false);                     // Disable power saving (critical!)
WiFi.setAutoReconnect(false);             // Manual reconnection handling
WiFi.setAutoConnect(false);               // Manual connection control
WiFi.setHostname(WIFI_HOSTNAME);          // mDNS hostname ("TikiRemote")
```

---

## Connection Strategy

### Phase 1: Network Scan

```
1. Clear NVS and reset radio (WiFi.disconnect(true, true) + mode OFF/STA)
2. Set station mode (WIFI_STA)
3. Disable auto-connect and auto-reconnect
4. Disable WiFi sleep for stable scanning
5. Scan all 2.4 GHz channels
6. If target SSID found:
   - Capture BSSID (MAC address)
   - Capture channel number
```

### Phase 2: BSSID-Locked Connection (Preferred)

If BSSID and channel were captured during scan:

```cpp
WiFi.begin(SSID_NAME, SSID_PASSWORD, target_channel, target_bssid, true);
```

**Benefits:**
- Faster association (no re-scan needed)
- More reliable in multi-AP environments
- Avoids channel hopping during connection

### Phase 3: Reconnection with Backoff

On disconnect, the WiFiManager implements exponential backoff:

| Attempt | Delay Before Retry |
|---------|-------------------|
| 1 | 2000ms |
| 2 | 3000ms |
| 3 | 4500ms |
| 4 | 6750ms |
| 5 | 10125ms |
| After 5 | Rescan networks |

### Phase 4: Zombie WiFi Detection

A "zombie WiFi" state occurs when `WiFi.status()` reports `WL_CONNECTED` but the connection is actually dead (can't reach gateway). This can happen when:

- The AP drops the client but the ESP32 doesn't receive the disconnect event
- Network routing issues prevent communication despite connection state

**Detection:** After 3 failed SignalK reconnection attempts, the SignalK client calls `wifiManager.checkGatewayReachable()` which attempts TCP connections to the gateway on ports 80 and 3000.

**Recovery:** If gateway is unreachable, `wifiManager.forceReconnect()` is called which:
1. Forces `WiFi.disconnect(true)` even if status shows connected
2. Resets WiFi state to DISCONNECTED
3. Triggers normal reconnection sequence

---

## SignalK Connection Health

The SignalK WebSocket client has multiple layers of health monitoring:

### WebSocket Ping/Pong Keepalive

**Configuration:** `config.pingpong_timeout_sec = 10` in `esp_websocket_client_config_t`

The ESP32 WebSocket library sends PING frames every 10 seconds. If no PONG is received, the library fires a `WEBSOCKET_EVENT_DISCONNECTED` event. This detects silent connection failures where TCP appears connected but data isn't flowing.

### Data Staleness Check

If no SignalK data is received for 30 seconds (`SIGNALK_CONNECTION_TIMEOUT_MS`), the `_checkConnectionHealth()` function forces reconnection. This is a fallback for cases where ping/pong doesn't detect the failure.

### Connection Status Events

| Event | Description | Recovery |
|-------|-------------|----------|
| `WEBSOCKET_EVENT_DISCONNECTED` | Connection lost | Auto-reconnect with backoff |
| `WEBSOCKET_EVENT_CLOSED` | Server closed connection cleanly | Auto-reconnect with backoff |
| `WEBSOCKET_EVENT_ERROR` | WebSocket error | Auto-reconnect with backoff |
| Health check timeout | No data for 30s | Force reconnect |

### UI Connection Status Overlay

When SignalK connection is lost, a centered overlay appears on the display:

| State | Overlay Message |
|-------|-----------------|
| `SK_RECONNECTING` | "RECONNECTING..." |
| `SK_ERROR` | "CONNECTION ERROR" |
| `SK_DISCONNECTED` | "DISCONNECTED" |
| `SK_CONNECTED` | (overlay hidden) |

**Implementation:** The overlay is defined in `src/user/screen_extensions.c` and updated via `updateUIOverlay()` called from the main loop (LVGL is not thread-safe, so updates are deferred from WebSocket callbacks).

### Critical: LVGL Thread Safety

**LVGL operations must only be called from the main loop context.** The WebSocket event handler runs in a separate FreeRTOS task. Calling LVGL functions from the WebSocket callback causes crashes or hangs.

**Pattern used:**
```cpp
// In WebSocket callback (signalk_client.cpp)
_setState(SK_RECONNECTING, "Connection lost");  // Sets flag only

// In main loop via loop() -> updateUIOverlay()
if (_ui_update_pending) {
    show_connection_lost_overlay("RECONNECTING...");  // Safe LVGL call
}
```

---

## Critical: Client-Side Timing Considerations

**The ESP32 WiFi stack runs in a separate FreeRTOS task.** Heavy operations in the main Arduino `loop()` can interfere with WiFi event processing, causing:

- Failed connections (`STA_DISCONNECTED` events)
- Dropped WebSocket messages
- Connection instability

### What Breaks WiFi

| Anti-Pattern | Why It's Bad |
|--------------|--------------|
| Heavy PROGMEM reads in tight loops | Flash reads block CPU, starve WiFi task |
| String comparisons every frame | Cumulative overhead adds up |
| Large data copies without yield | WiFi events queue up |
| Updating UI with invalid/no data | Unnecessary work during connection |
| Blocking operations > 10ms | WiFi events may time out |

### What Works

| Pattern | Why It's Safe |
|---------|---------------|
| Early exit on no data | Zero work when disconnected |
| Pointer arithmetic instead of strcmp | O(1) vs O(n) operations |
| Validity checks before work | Skip unnecessary iterations |
| Pre-computed values at init | Move work out of hot path |
| Yield in long loops | `yield()` or `vTaskDelay(1)` |

### Concrete Example: Metadata Binding

**BAD (Broke WiFi):**
```cpp
void signalkBindingUpdateAllWidgets(void) {
    InstrumentData data = instrumentDataGet();
    
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        // ~7 strcmp_P() calls per binding, ~70 total every 500ms!
        if (strcmp_P(path, path_wind_speed_apparent) == 0) {
            value = data.aws_knots;
        }
        else if (strcmp_P(path, path_wind_speed_true) == 0) {
            value = data.tws_knots;
        }
        // ... more comparisons ...
        
        lv_label_set_text(widget, str);  // Even with no valid data!
    }
}
```

**GOOD (WiFi Stable):**
```cpp
void signalkBindingUpdateAllWidgets(void) {
    InstrumentData data = instrumentDataGet();
    
    // Early exit - no work when disconnected
    if (data.last_update == 0) return;
    
    InstrumentData* original = instrumentDataGetPtr();
    
    for (int i = 0; bindings[i].signalk_path != nullptr; i++) {
        // Skip invalid data
        if (binding->valid_ptr != nullptr && !*(binding->valid_ptr)) {
            continue;
        }
        
        // O(1) pointer arithmetic instead of strcmp_P
        ptrdiff_t offset = (char*)binding->storage_ptr - (char*)original;
        float value = *(float*)((char*)&data + offset);
        
        lv_obj_t* widget = binding->widget_getter();
        if (widget == nullptr) continue;
        
        lv_label_set_text(widget, str);
    }
}
```

### Main Loop Timing Budget

The main loop runs every 10ms with `delay(10)`:

| Operation | Budget | Notes |
|-----------|--------|-------|
| WiFi housekeeping | ~1ms | `wifiManager.loop()` |
| SignalK housekeeping | ~1ms | `signalkClient.loop()` |
| LVGL timer handler | ~1-5ms | `displayManager.loop()` |
| UI updates (every 500ms) | ~2-5ms | `instrumentDataUpdateUI()` |
| **Remaining for WiFi** | ~3-6ms | Must not be blocked! |

If any single operation exceeds ~10ms, WiFi events may be delayed and cause disconnections.

---

## Troubleshooting

### ESP32 Sees Network but Won't Connect

1. **Check security**: Use WPA2-PSK with CCMP only
2. **Check password**: Verify exact password (case-sensitive)
3. **Disable advanced features**: PMF, 802.11r/k/v, band steering
4. **Try fixed channel**: 1, 6, or 11

### Connection Drops After Code Changes

1. **Check main loop timing**: Is new code blocking?
2. **Add early exits**: Skip work when no data
3. **Profile with Serial**: Add timing measurements
4. **Revert and test**: Binary search for problematic change

### WiFi Status Codes

| Code | Constant | Meaning |
|------|----------|---------|
| 0 | `WL_IDLE_STATUS` | Idle, not connected |
| 1 | `WL_NO_SSID_AVAIL` | SSID not found |
| 2 | `WL_SCAN_COMPLETED` | Scan finished |
| 3 | `WL_CONNECTED` | Connected successfully |
| 4 | `WL_CONNECT_FAILED` | Connection attempt failed |
| 5 | `WL_CONNECTION_LOST` | Connection lost after being connected |
| 6 | `WL_DISCONNECTED` | Disconnected |

### SignalK Reconnection Behavior

When SignalK WebSocket disconnects:

1. **Event fires** - `WEBSOCKET_EVENT_DISCONNECTED` or `_CLOSED` detected
2. **UI updated** - Overlay shows "RECONNECTING..." (deferred to main loop)
3. **Minimum delay** - 2 second wait before first reconnect attempt
4. **Client abandoned** - Old WebSocket client pointer abandoned (not destroyed - see note below)
5. **Reconnect attempt** - New WebSocket client created and connected
6. **Exponential backoff** - Delay doubles on each failure (max 60s)
7. **Zombie check** - After 3 failures, gateway reachability checked

**Important: WebSocket Client Cleanup**

`esp_websocket_client_stop()` and `esp_websocket_client_destroy()` can block indefinitely when the server is unreachable, triggering the ESP32 task watchdog (5 second timeout).

**Solution:** The old client pointer is abandoned without calling destroy(). This causes a small memory leak (~1-2KB per reconnection) but prevents crashes. For typical use (occasional reconnections), this is acceptable.

---

## Serial Log Examples

### Successful Connection

```
[WiFi][00008177] SCAN_DONE networks=13 duration=6608ms
[WiFi][00008177] SCAN_RESULT ssid=OpenPlotter rssi=-66 channel=1 bssid=D8:3A:DD:FD:4B:D9
[WiFi][00008188] TARGET_FOUND ssid=OpenPlotter rssi=-66 channel=1 bssid=D8:3A:DD:FD:4B:D9
[WiFi][00008281] CONNECT_START ssid=OpenPlotter attempt=1 reconnect=false
[WiFi][00008792] CONNECT_METHOD bssid_locked channel=1 bssid=D8:3A:DD:FD:4B:D9
[WiFi][00008833] EVENT=STA_CONNECTED
[WiFi][00008857] EVENT=GOT_IP ip=10.42.0.240
[WiFi][00009299] CONNECT_SUCCESS duration=1018ms rssi=-63 ip=10.42.0.240 gateway=10.42.0.1

✓ WiFi Connected
  IP: 10.42.0.240
  Gateway: 10.42.0.1
  RSSI: -63 dBm
  Channel: 1
  MAC: D8:3B:DA:42:7D:64
```

### AUTH_EXPIRE After ESP32 Reboot

If the ESP32 reboots (firmware upload, power cycle, reset) while connected, the AP may hold a stale association for up to 300 seconds (default `ap_max_inactivity`). During this window, the ESP32's new AUTH requests can fail:

```
[WiFi][00008300] CONNECT_START ssid=OpenPlotter attempt=1 reconnect=false
[WiFi][00008812] CONNECT_METHOD bssid_locked channel=1 bssid=D8:3A:DD:FD:4B:D9
[WiFi][00009850] EVENT=STA_DISCONNECTED reason=2 (AUTH_EXPIRE)
[WiFi][00023812] CONNECT_FAILED duration=15012ms timeout=15000ms
```

**This is expected behavior**, not a code bug. The ESP32 reboots without sending a deauthentication frame, so the AP doesn't know the client is gone. The reconnection backoff will retry and succeed once the AP clears the stale entry.

**During development**, you can clear the stale association immediately from the Pi:

```bash
ssh -T -o StrictHostKeyChecking=no pi@10.42.0.1 "sudo wpa_cli -i wlan1 deauthenticate D8:3B:DA:42:7D:64"
```

### Failed Connection (Main Loop Blocking)

```
[WiFi][00008177] SCAN_DONE networks=13 duration=6608ms
[WiFi][00008188] TARGET_FOUND ssid=OpenPlotter rssi=-49 channel=1 bssid=D8:3A:DD:FD:4B:D9
[WiFi][00008281] CONNECT_START ssid=OpenPlotter attempt=1 reconnect=false
[WiFi][00009300] EVENT=STA_DISCONNECTED    <-- Disconnected ~1s after connect
[WiFi][00010300] EVENT=STA_DISCONNECTED
[WiFi][00013281] CONNECT_STATUS status=6 (DISCONNECTED) elapsed=5000ms
[WiFi][00023281] CONNECT_FAILED duration=15000ms timeout=15000ms

✗ WiFi Disconnected
```

**Diagnosis**: Repeated `STA_DISCONNECTED` immediately after `CONNECT_START` (without `AUTH_EXPIRE` reason) indicates the WiFi task was starved during the connection handshake. Check main loop for blocking operations.

---

## Network Diagram

```
                         OpenPlotter Hotspot (10.42.0.x)
                    ┌─────────────────────────────────────┐
                    │                                     │
┌─────────────────┐ │  WiFi 2.4 GHz (wlan1)  ┌──────────────────┐
│   ESP32-S3      │◄┼──────────────────────►│   Raspberry Pi   │
│  TikiRemote     │ │                        │   OpenPlotter    │
│  (10.42.0.240)  │ │                        │   wlan1: AP      │
└─────────────────┘ │                        │   (10.42.0.1)    │
        │           │                        │                  │
        │  WebSocket│(port 3000)             │   wlan0: STA     │
        └───────────┼─────────────────►│   (home network)  │
                    │                        └────────┬─────────┘
                    └─────────────────────────────────┘
                                                      │ Home WiFi
                                                      │ (wlan0)
                                              ┌───────┴────────┐
                                              │  Home Router   │
                                              │  (openplotter  │
                                              │   .local)      │
                                              └───────┬────────┘
                                                      │
                                              ┌───────┴────────┐
                                              │  Dev Laptop    │
                                              │  (SSH debug)   │
                                              └────────────────┘

  ESP32 → Pi:  always via wlan1 hotspot (10.42.0.1)
  Laptop → Pi: via hotspot (10.42.0.1) — primary, always works
                or via LAN (mDNS: openplotter.local) — dev convenience only
```

### SSH (debugging)

The Pi's hotspot IP is always `10.42.0.1`. Use this for all SSH access:

```bash
ssh pi@10.42.0.1
```

> **Note:** `openplotter.local` (mDNS) only works when the Pi is on a LAN with
> avahi/mDNS. In production (on the boat), only the hotspot network exists —
> `openplotter.local` will **not** resolve. Always use `10.42.0.1`.

| Dev machine connected to | SSH command | Notes |
|--------------------------|-------------|-------|
| `OpenPlotter` hotspot | `ssh pi@10.42.0.1` | **Primary — always works** |
| Shared LAN (dev only) | `ssh pi@openplotter.local` | mDNS — requires avahi on LAN |

### Serial Monitor (ESP32 debugging)

Use PlatformIO to build, upload, and monitor serial output in one command:

```bash
cd TikiRemote
pio run -e esp32-s3-devkitc-1 -t upload -t monitor
```

To monitor only (no upload):

```bash
pio device monitor -b 115200
```

Key serial events to watch for:
- `CONNECT_SUCCESS duration=XXXms` — healthy connection (expect ~1000ms)
- `EVENT=STA_DISCONNECTED reason=X` — check reason code (see WiFi Status Codes table)
- `RECONNECT_ATTEMPT` / `RECONNECT_BACKOFF` — reconnection in progress
- `GATEWAY_UNREACHABLE` — zombie WiFi detected

---

## Modifying WiFi Settings

To change networks, edit `include/config.h`:

```cpp
#define WIFI_SSID "YourNetworkName"
#define WIFI_PASSWORD "YourPassword"
#define SIGNALK_HOST "192.168.1.100"
#define SIGNALK_PORT 3000
```

Then rebuild and flash:
```bash
pio run -e esp32-s3-devkitc-1 -t upload
```

---

## References

- [ADR-001: WiFi Connection Strategy](adr/001-wifi-connection-strategy.md) - Design decisions
- [ADR-002: SignalK Metadata Binding](adr/002-signalk-metadata-binding.md) - WiFi stability findings
- [RTL8811AU Driver Guide](rtl8811au_driver_guide.md) - USB WiFi adapter for Pi
- [OpenPlotter Scripts](../openplotter/README.md) - AP configuration and driver scripts
- [SignalK Dataflow Design](design/signalk-metadata-binding-dataflow.md) - Two-thread architecture
- [WiFiManager Source](../src/wifi/wifi_manager.cpp) - Connection implementation
- [Agent Guidelines](../agents.md) - Debugging procedures and project rules