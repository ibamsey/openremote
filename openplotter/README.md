# OpenPlotter helper scripts (ESP32 WiFi compatibility)

These scripts are **not part of the standard OpenPlotter distribution**. They were added to support the ESP32 client requirements for this project (OpenRemote), and to make future OpenPlotter installs reproducible.

## Callout: required for new / rebuilt OpenPlotter installs

If you reinstall OpenPlotter, replace the SD card, or recreate the hotspot, you must **copy these scripts onto the Pi** and run the config script again. OpenPlotter’s built-in hotspot helper does **not** set a WiFi channel, which can reintroduce ESP32 connection failures.

Quick setup (connect your dev machine to the `OpenPlotter` hotspot first):

```bash
scp openplotter/*.sh pi@10.42.0.1:/home/pi/
ssh pi@10.42.0.1 "chmod +x /home/pi/*.sh"
ssh pi@10.42.0.1 "sudo /home/pi/esp32-ap-config.sh"
```

## What problem these scripts solve

We hit a failure mode where the ESP32 **could see** the `OpenPlotter` SSID, but would not reliably connect when there was a **channel mismatch** (for example, configuration indicated channel 7, but the AP was actually operating on channel 1).

We also hit a failure mode on Raspberry Pi’s Broadcom WiFi (`brcmfmac` / BCM43455) when running **concurrent AP + STA** mode, which can present as kernel errors like:
- `brcmf_cfg80211_stop_ap: setting AP mode failed -52`

For this project we do **not** need concurrent mode. The simplest, most reliable approach is **single AP mode**:
- The Pi runs the `OpenPlotter` hotspot on **`wlan1`** (USB adapter) for ESP32 connectivity
- Built-in WiFi (`wlan0`) can be used for STA mode (internet access) without conflicts
- Your laptop and the ESP32 both connect to the `OpenPlotter` hotspot
- SSH access works over the hotspot network (Pi at `10.42.0.1`)

The safest approach is:
- Configure the OpenPlotter hotspot to a **fixed 2.4GHz channel** (recommend **1**, **6**, or **11**)
- Use **WPA2-PSK (RSN) + CCMP-only**
- Disable features that can break ESP32 compatibility (PMF required, mixed ciphers, etc.)

## Script overview

- **`esp32-ap-config.sh`**: Applies an ESP32-compatible configuration to the NetworkManager connection `OpenPlotter-Hotspot` using `nmcli`. Also backs up the `.nmconnection` file.
- **`esp32-ap-restore.sh`**: Convenience wrapper that re-runs `esp32-ap-config.sh`.
- **`esp32-ap-startup.sh`**: A boot-time “sanity check” script that applies the config if needed and ensures the AP is up.
- **`wifi_audit.sh`**: Captures a full WiFi configuration snapshot (interfaces, NM connections, AP config, regulatory domain, recent NM errors).
- **`wifi_debug.sh`**: Tails NetworkManager/hostapd/dnsmasq logs for live debugging.
- **`rtl8811au-install.sh`**: Installs RTL8811AU driver for TP-Link AC600 USB WiFi adapter (see USB Adapter section below).
- **`rtl8811au-rollback.sh`**: Removes RTL8811AU driver and restores system to pre-installation state.
- **`rtl8811au-verify.sh`**: Verifies RTL8811AU driver installation and USB adapter status.
- **`openplotter-boot.sh`**: **Recommended** boot script that configures both AP (wlan1) and STA (wlan0) on system startup.
- **`openplotter-cleanup.sh`**: Removes temporary files from driver installation while preserving build tools.

## USB WiFi Adapter (Recommended - for ESP32 AP)

Using a USB WiFi adapter for the ESP32 AP provides better stability and isolation. The recommended setup is:
- **USB adapter (`wlan1`)**: Runs the `OpenPlotter` AP for ESP32 connectivity
- **Built-in WiFi (`wlan0`)**: Used for STA mode (internet access) without conflicts

This avoids the Broadcom driver issues seen in concurrent AP+STA mode and provides better reliability.

### Supported Adapters

**Tested and working:**
- **TP-Link AC600 (RTL8811AU)**: Requires driver installation (see below)

**Recommended (built-in kernel support, no driver needed):**
- TP-Link TL-WN725N (RTL8188EUS) - 150Mbps
- Edimax EW-7811Un (RTL8188CUS) - 150Mbps
- Panda PAU06 (RT5372) - 300Mbps

### Installing RTL8811AU Driver (TP-Link AC600)

The TP-Link AC600 uses the RTL8811AU chipset, which requires a driver to be installed from source.

**Prerequisites:**
- Pi must be connected to a network (for downloading dependencies)
- SSH access must be available (installation preserves SSH connectivity)

**Installation:**

> **Note:** Driver installation happens before the USB adapter runs the AP, so the
> hotspot at `10.42.0.1` is not available yet. SSH to the Pi using whatever network
> you share (e.g. `10.42.0.1` if the hotspot is already up, or the Pi's LAN IP).

```bash
# Copy scripts to Pi (substitute PI_IP with the Pi's current IP)
scp openplotter/rtl8811au-*.sh pi@<PI_IP>:/home/pi/
ssh pi@<PI_IP> "chmod +x /home/pi/rtl8811au-*.sh"

# Run installation (preserves SSH on wlan0, which will be used for STA mode)
ssh pi@<PI_IP> "sudo /home/pi/rtl8811au-install.sh"
```

**Verification:**

```bash
ssh pi@<PI_IP> "/home/pi/rtl8811au-verify.sh"
```

**Rollback (if needed):**

```bash
ssh pi@<PI_IP> "sudo /home/pi/rtl8811au-rollback.sh"
```

**After installation:**

1. **Verify USB adapter appears** (usually as `wlan1`):
   ```bash
   nmcli device status
   ip link show
   ```

2. **Configure built-in WiFi (wlan0) for STA mode** (connect to your internet network):
   ```bash
   nmcli device wifi connect "YOUR_NETWORK" password "YOUR_PASSWORD" ifname wlan0
   ```

3. **Configure USB adapter (wlan1) for AP mode** (for ESP32):
   ```bash
   sudo /home/pi/esp32-ap-config.sh
   ```

**Safety features:**
- Installation creates full backup of system state
- Never touches existing network configurations during installation
- All changes are isolated to USB adapter (`wlan1`) only
- After installation, `wlan1` will be used for the ESP32 AP, `wlan0` for internet (STA mode)
- Complete rollback capability to restore original state

## Deploying to a new OpenPlotter install

From your dev machine (connect to the `OpenPlotter` hotspot, or use the Pi's LAN IP):

```bash
scp openplotter/*.sh pi@10.42.0.1:/home/pi/
ssh pi@10.42.0.1 "chmod +x /home/pi/*.sh"
ssh pi@10.42.0.1 "sudo /home/pi/esp32-ap-config.sh"
```

## Verifying the AP is configured correctly

Run on the Raspberry Pi:

```bash
nmcli connection show "OpenPlotter-Hotspot" | grep -E "ssid|band|channel|pmf|proto|pairwise|group|auth-alg"
nmcli device status
```

You should see:
- SSID: `OpenPlotter`
- Band: `bg` (2.4GHz)
- Channel: **fixed** (project baseline: **1**)
- Security: `rsn` + `ccmp` (pairwise and group)
- PMF: `0` (not required)

## SSH access (debugging)

The Pi's hotspot IP is always `10.42.0.1`. Use this for all SSH access:

```bash
ssh pi@10.42.0.1
```

If your dev machine is on a shared LAN (not the hotspot), you can also use the Pi's LAN IP or `openplotter.local` (mDNS, dev convenience only — not available in production).

| Dev machine connected to | SSH command | Notes |
|--------------------------|-------------|-------|
| `OpenPlotter` hotspot | `ssh pi@10.42.0.1` | **Primary — always works** |
| Shared LAN (dev only) | `ssh pi@openplotter.local` | mDNS — requires avahi on LAN |

## Boot Configuration

### Recommended: Full Boot Script

The `openplotter-boot.sh` script handles both AP and STA configuration on boot:
- Ensures `wlan1` (USB adapter) runs the OpenPlotter AP
- Configures `wlan0` (built-in) to auto-connect to saved WiFi networks (e.g., mobile hotspot)

**Install as systemd service:**

1. Create systemd service file:
   ```bash
   sudo nano /etc/systemd/system/openplotter-boot.service
   ```

2. Add the following content:
   ```ini
   [Unit]
   Description=OpenPlotter WiFi Boot Configuration
   After=NetworkManager.service
   Wants=NetworkManager.service

   [Service]
   Type=oneshot
   ExecStart=/home/pi/openplotter-boot.sh
   RemainAfterExit=yes

   [Install]
   WantedBy=multi-user.target
   ```

3. Enable and start the service:
   ```bash
   sudo systemctl daemon-reload
   sudo systemctl enable openplotter-boot.service
   sudo systemctl start openplotter-boot.service
   ```

4. Check status:
   ```bash
   sudo systemctl status openplotter-boot.service
   ```

### Alternative: AP-Only Startup Script

If you only need AP configuration (not STA auto-connect), use `esp32-ap-startup.sh`:

```ini
[Unit]
Description=Ensure OpenPlotter hotspot settings for ESP32
After=NetworkManager.service
Wants=NetworkManager.service

[Service]
Type=oneshot
ExecStart=/home/pi/esp32-ap-startup.sh

[Install]
WantedBy=multi-user.target
```

### Connecting wlan0 to Mobile Hotspot

To enable automatic connection to a mobile hotspot on boot:

1. **Connect once manually** (this saves the connection):
   ```bash
   nmcli device wifi connect "YOUR_HOTSPOT_NAME" password "YOUR_PASSWORD" ifname wlan0
   ```

2. **Enable auto-connect** (if not already enabled):
   ```bash
   nmcli connection modify "YOUR_HOTSPOT_NAME" connection.autoconnect yes
   ```

3. **Verify**:
   ```bash
   nmcli connection show "YOUR_HOTSPOT_NAME" | grep autoconnect
   ```

The `openplotter-boot.sh` script will automatically activate saved connections on boot.

## Notes about OpenPlotter internals

OpenPlotter itself creates the AP using NetworkManager (connection file `OpenPlotter-Hotspot.nmconnection`). Some installations enable a systemd oneshot service `create_ap_interface.service` that creates a virtual AP interface (often `wlan9`) for concurrent AP+STA use.

The OpenPlotter `ap.py` helper (from `openplotterSettings`) creates the connection file, but **does not set a channel**, so a reinstall/recreate can revert you to a channel that doesn’t match the project’s expectation unless you explicitly set it.

If `create_ap_interface.service` is enabled, disable it to prevent `wlan9` being created:

```bash
sudo systemctl disable --now create_ap_interface.service
```

