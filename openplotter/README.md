# OpenPlotter helper scripts (ESP32 WiFi compatibility)

These scripts are **not part of the standard OpenPlotter distribution**. They were added to support the ESP32 client requirements for this project (OpenRemote), and to make future OpenPlotter installs reproducible.

## Callout: required for new / rebuilt OpenPlotter installs

If you reinstall OpenPlotter, replace the boot drive (Lexar NS100 SATA SSD), or recreate the hotspot, you must **copy these scripts onto the Pi** and run the config script again. OpenPlotter’s built-in hotspot helper does **not** set a WiFi channel, which can reintroduce ESP32 connection failures.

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

## BMP280 / BME280 (barometric sensor)

Pressure and cabin temperature come from a **BMP280 at I2C address `0x76`** (bus 1). Two paths can publish to SignalK:

| Path | Service / plugin |
|------|------------------|
| OpenPlotter I2C | `openplotter-i2c-read.service` → `OpenPlotter.I2C.BMP280` |
| SignalK plugin | `signalk-raspberry-pi-bme280` → `environment.inside.salon` |

**If the SignalK plugin fails after a Node.js upgrade**, the `i2c-bus` native module must be rebuilt. **If init fails with `EIO`**, the address is probably wrong — this boat uses **`0x76`**, not `0x77`. Fix on the Pi:

```bash
bash ~/fix-signalk-bme280.sh
```

(Script in `openplotter/fix-signalk-bme280.sh` — copy to `/home/pi/` first.)

## True wind (SignalK Derived Data)

True wind direction and speed are **not** computed on the ESP32. OpenPlotter runs SignalK with the **Derived Data** plugin (`signalk-derived-data`). For this project (GPS SOG + pypilot IMU, no paddle wheel), enable:

- **Heading:** `heading`, `magneticVariation`
- **Wind:** `groundWind` (not the legacy `trueWind` option — it does nothing in v1.44.2)

That publishes:

| Instrument | SignalK path |
|------------|--------------|
| TWD | `environment.wind.directionTrue` |
| TWS | `environment.wind.speedOverGround` (wind namespace, not `speedTrue`) |

The ESP32 firmware subscribes to both `speedTrue` and `environment.wind.speedOverGround` so TWS works with either calculator.

**Full setup guide:** [OpenPlotter True Wind Setup](../docs/openplotter_true_wind_setup.md) — plugin admin UI, sksim bench testing, serial provider IDs (`wind` on `ttyOP_4`, GPS source-priority pitfalls), and troubleshooting.

**Plugin config file on Pi:** `/home/pi/.signalk/plugin-config-data/derived-data.json`  
**Admin URL:** `http://<pi-ip>:3000/admin/#/server/plugins/derived-data` (login required to save)

## SOG MAX and AVG (speed-wind-averaging)

The Speed panel MAX and AVG labels use the **`signalk-speed-wind-averaging`** plugin, not Derived Data.

| Display | SignalK path | Notes |
|---------|--------------|-------|
| MAX | `navigation.speedPeriodMax` | Rolling max over `averagingPeriod` (default 20 s) |
| AVG | `navigation.speedPeriodAverage` | Rolling average over same period |

Do **not** bind to `navigation.speedMax` or `navigation.speedAverage` — those paths are not populated on this server (404 in REST API).

**Full setup guide:** [OpenPlotter SOG Statistics](../docs/openplotter_sog_statistics.md)

**Plugin config file on Pi:** `/home/pi/.signalk/plugin-config-data/signalk-speed-wind-averaging.json`

## No RTC, clock, and log interpretation

This Pi has **no battery-backed real-time clock** (`timedatectl` shows `RTC time: n/a`). After power-on the system clock is wrong until something sets it.

| When | Typical clock source | Can you trust log dates? |
|------|----------------------|---------------------------|
| At home on internet | NTP (`System clock synchronized: yes`) | **Yes** — filenames like `skserver-raw_2026-08-27T17.log` match reality |
| On the boat, no internet | Wrong at boot; may jump later | **No** — same voyage may produce `2080-*.log` files |
| After unclean power-off | Often nonsense until corrected | **No** |

The SignalK **`set-system-time`** plugin is enabled with `preferNetworkTime: true` (`plugin-config-data/set-system-time.json`). NTP wins when online. GPS RMC *may* set time on the boat when there is a fix and no network — treat that as possible but unverified.

**Do not use** these for off-boat forensics:

- Raw log **filenames** (`skserver-raw_2080-01-12T07.log` is a misdated session, not the year 2080)
- **`last reboot`** wall-clock times (recorded before NTP corrects the clock)
- Journal **wall-clock gaps** (e.g. an apparent “2 h SignalK delay” was a clock jump; monotonic time shows SignalK ready in ~45 s on cold boot)

**Do use:**

- **`journalctl -b 0 -o short-monotonic`** — seconds since kernel start; reliable within one boot
- **MWV counts inside a file** — healthy NASA wind ≈ **30k+ `$WIMWV` sentences per hour**; a few hundred or zero in a long session means the feed failed
- **SignalK API** — `curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent` should return a value, not 404, when wind is working

### Boot order and timing (auto-started services)

From power-on, the marine stack starts roughly as:

| Monotonic time | Service / event |
|----------------|-----------------|
| ~13 s | `pypilot_boatimu` — IMU ready |
| ~16 s | `openplotter-i2c-read`, `openplotter-pypilot-read` |
| ~44 s | **`signalk.service`** — serial providers (wind on `ttyOP_4`) and HTTP `:3000` |
| ~3 min | WiFi AP `10.42.0.1` on `wlan1` (`openplotter-boot.service` after NetworkManager) |

**Not auto-started:** OpenCPN (`autostart = 0` in `openplotter.conf`). **Cron `@reboot`:** `opencpn-autoheal.sh boot` (config check only).

The ESP32 display needs the AP (~3 min) plus reconnect time; wind on the Pi itself should be available ~1 min after power-on if the instrument is powered.

### Debugging apparent wind (without garbling the serial port)

Garbled output from `cat /dev/ttyOP_4` or minicom **while SignalK is running** is normal — Linux serial ports are exclusive. That is not evidence of bad wiring.

**Do not open the wind port in a terminal while SignalK is running.** Instead:

| Bench testing without the instrument | Use the [NASA Wind Simulator](../nasa-wind-simulator/README.md) (ESP32 `$WIMWV` @ 4800 on `ttyOP_4`) and [debug protocol](../nasa-wind-simulator/docs/debug-protocol.md). Documented problem: [post-boot ingest stall](../docs/wind_post_boot_ingest_stall.md). Fixture sentences were captured from these logs:

```bash
# What SignalK actually received (works even when the clock is wrong)
grep -c MWV /home/pi/.signalk/skserver-raw_*.log | tail -5

# Who owns the port (expect one node PID)
sudo lsof /dev/ttyAMA4

# Live SignalK path
curl -s http://localhost:3000/signalk/v1/api/vessels/self/environment/wind/speedApparent
```

If MWV count is rising but the API is 404, restart SignalK: `sudo systemctl restart signalk`. If MWV count stays near zero with only SignalK on the port, the problem is upstream of SignalK (instrument power, cable, or unit).

## OpenCPN, oeSENC charts, and serial ports

OpenCPN on this boat uses **o-charts** oeSENC charts in `/home/pi/Charts/oeuSENC-UK/`. Licensed chart files and key XMLs must not be deleted.

**Critical: how the chart database gets (and stays) broken.** OpenCPN's startup chart-database rebuild runs **before plugins load** (`OnInitTimer` case 0 vs plugin load in case 2, verified in the 5.10.2 source). So if `chartlist.dat` is missing or empty at startup, the rebuild scans only built-in formats (`*.kap`, `*.s57`, cm93, mbtiles) and **never `*.oesu`**, producing an empty database. Worse, it then stamps the chart directory with a "content fingerprint" (`ChartDir1=/path^1800666087610478903` in `opencpn.conf`), so every later scan reports "No change detected" and keeps the empty database forever. This is what killed the charts on Friday (plugin was disabled during a rebuild) and again after every startup-time rebuild attempt.

**Data connections:** OpenCPN must use **SignalK `localhost:3000` only**. Do not add serial connections to `ttyOP_*` while SignalK is running.

**NASA wind (`ttyOP_4` @ 4800):** SignalK is the **only** process that may read this port. OpenCPN and the ESP32 display get wind over SignalK (WebSocket / SignalK connection), never direct serial.

Restore helpers (on the Pi, after `~/opencpn-backup.sh`):

```bash
python3 ~/fix-opencpn-ocharts-auth.py   # shop login + chart display flags
python3 ~/restore-opencpn-config.py     # SignalK-only connections
```

**Recovery procedure (verified working 2026-08-24):** the rescan must be run from the **running** OpenCPN GUI so the o-charts plugin has registered `*.oesu` handling.

1. Make sure the plugin section in `opencpn.conf` is sane (see below), then start OpenCPN normally.
2. If `opencpn.conf` has a fingerprint on the chart dir (`ChartDir1=/home/pi/Charts/oeuSENC-UK^<digits>`), remove the `^<digits>` suffix first (with OpenCPN stopped) — otherwise the scan will say "No change detected" and do nothing.
3. In OpenCPN: **Options → Charts → Chart Files** → tick **Scan Charts and Update Database** → **OK**.
4. The scan takes ~2 minutes for 806 charts. Success: `chartlist.dat` grows from 42 bytes to ~550 KB, the log shows `Searching directory ... for *.oesu` followed by `Loading chart data for ... .oesu`, and detailed charts render. Charts survive restarts from then on.

For headless recovery, `gui-helper.sh` (copy to the Pi) drives the GUI over SSH with `xdotool`/`scrot`: `/tmp/gui.sh click X Y`, `/tmp/gui.sh shot`. Note the Pi screen is 1280×800.

Config keys that must be right in `/home/pi/.opencpn/opencpn.conf` (exact format matters — no quotes):

```ini
[PlugIns/libo-charts_pi.so]
bEnabled=1
installedChartListData=British Isles 2025;2025/1-2;2026-04-22;Installed, Up-to-date.
```

Do **not** add an `installedKeyFileData=` line (unknown format; key files `ChartList.XML` / `oeuSENC-UK-Frygga.XML` are auto-discovered in the chart folder). Shop credentials live in `[PlugIns/ocharts]` (`systemName=Frygga`, `loginUser`, `loginKey`) and can be recovered from old OpenCPN logs with `fix-opencpn-ocharts-auth.py`.

**Shop error code 5 (“plugin version is obsolete”):** the o-charts shop API requires a current plugin. On the Pi (Debian 12 arm64): `bash ~/upgrade-o-charts-plugin.sh` (installs v2.2.1 from the official OpenCPN plugin catalog). Then restart OpenCPN and log in again on the o-charts tab. This is only needed for shop access (downloads/updates) — rendering already-installed charts does not need the shop.

**Expired charts still render.** The British Isles 2025 set expired 2026-04-22; that only blocks updates, not display on the licensed system (**Frygga**). `ShowExpiredCharts=1` is set in `[PlugIns/ocharts]`.

## Shutdown procedure (avoid config corruption)

**Hardware:** this OpenPlotter Pi boots from a **Lexar NS100** 2.5" SATA SSD (not SD card). That avoids SD wear and most filesystem-level corruption, but it does **not** prevent application config loss: OpenCPN rewrites `opencpn.conf` on exit and when Options closes, and the NS100 has no power-loss-protection capacitors — kill power mid-write and you get exactly the Friday failure (truncated config → empty chart database). The auto-heal script below catches that at next boot.

OpenCPN saves settings on exit. Unclean power-off can corrupt `opencpn.conf` and chart plugin state.

1. Close OpenCPN completely (wait until it has exited).
2. On the Pi: `sudo shutdown -h now`
3. Do not remove power while OpenCPN is still running.

On-Pi config backup before changes:

```bash
~/opencpn-backup.sh
```

## Repository layout

This repo (**OpenRemote**) is primarily an ESP32-S3 e-ink instrument firmware project. OpenPlotter/Pi tooling lives under `openplotter/` so boat-side config, recovery scripts, and dev-machine backups stay in one place.

```
openremote/                          # repo root (PlatformIO / ESP32 firmware)
├── AGENTS.md                        # agent entry point — points here for Pi/chart recovery
├── instrument.eez-project           # EEZ Studio UI source
├── include/                         # ESP32 headers (config.h, bindings, WiFi, etc.)
├── src/
│   ├── main.cpp                     # firmware entry
│   ├── ui/                          # EEZ-generated — DO NOT EDIT
│   ├── user/                        # custom UI + SignalK bindings — safe to edit
│   ├── signalk/                     # WebSocket client
│   ├── wifi/                        # WiFi manager
│   └── display/                     # e-ink display driver
├── docs/                            # architecture, ADRs, OpenPlotter setup guides
├── tools/                           # dev helpers (WiFi test monitors)
└── openplotter/                     # Pi scripts + config mirrors (see below)
```

### `openplotter/` — scripts, config sync, chart backup

```
openplotter/
├── README.md                        # full Pi/OpenCPN/SignalK documentation (this file)
│
├── *.sh, *.py, sync-config.ps1      # deployable scripts (copy to Pi as ~/scriptname)
│   ├── esp32-ap-*.sh                # WiFi hotspot for ESP32
│   ├── rtl8811au-*.sh               # USB WiFi adapter driver
│   ├── openplotter-boot.sh          # boot: AP + STA
│   ├── opencpn-autoheal.sh          # → /home/pi/opencpn-autoheal.sh on Pi
│   ├── opencpn-backup.sh            # manual on-Pi backup
│   ├── fix-opencpn-ocharts-auth.py  # restore shop creds + chart flags
│   ├── restore-opencpn-config.py    # SignalK-only connections
│   ├── upgrade-o-charts-plugin.sh   # o-charts plugin upgrade
│   └── sync-config.ps1              # pull Pi config into live-config/ (Windows)
│
├── live-config/                     # git-tracked read-only mirror from Pi
│   ├── current/                     # latest sync — "known good" reference
│   │   ├── SYNC_INFO.txt
│   │   └── home/pi/
│   │       ├── .opencpn/opencpn.conf
│   │       ├── .opencpn/chartlist.dat      # only if healthy (>64 B)
│   │       ├── .openplotter/openplotter.conf
│   │       └── .signalk/settings.json
│   │           └── plugin-config-data/*.json
│   └── snapshots/<YYYYMMDD-HHMMSS>/ # point-in-time copies (same tree as current/)
│
└── charts-backup/                   # LOCAL ONLY — git-ignored (~1.2 GB)
    ├── pi-charts-YYYYMMDD.tar       # full /home/pi/Charts tarball
    ├── ChartList.XML                # licence key (visibility copy)
    └── oeuSENC-UK-Frygga.XML        # licence key (visibility copy)
```

### Three backup tiers (what lives where)

| Tier | Location | In git? | Contents | Purpose |
|------|----------|---------|----------|---------|
| **1. Config sync** | `openplotter/live-config/` | Yes | OpenCPN, SignalK, OpenPlotter conf (+ healthy chartlist.dat) | Versioned reference; restore config text files |
| **2. Chart archive** | `openplotter/charts-backup/` | No (`.gitignore`) | Full oeSENC chart set + licence XMLs | Irreplaceable if shop download expired |
| **3. Pi auto-heal** | `/home/pi/opencpn-backups/auto/` on Pi | No | Rolling snapshots of `opencpn.conf` + `chartlist.dat` | Boot-time restore after power-loss corruption |

Tier 1: run `sync-config.ps1` from Windows (read-only SSH pull).  
Tier 2: refresh manually when charts change (tar over SSH — use `cmd /c` redirect on Windows, not PowerShell `>`).  
Tier 3: automatic on the Pi via cron (`opencpn-autoheal.sh`).

### Pi paths (live system — not in repo)

```
/home/pi/
├── Charts/oeuSENC-UK/               # licensed oeSENC charts (~806 .oesu files)
├── .opencpn/opencpn.conf            # OpenCPN settings (fragile on unclean power-off)
├── .opencpn/chartlist.dat           # chart index (~556 KB when healthy; 42 B = broken)
├── .signalk/                        # SignalK server config
├── .openplotter/openplotter.conf    # OpenPlotter app settings
├── opencpn-autoheal.sh              # copied from repo; cron @reboot + daily snapshot
└── opencpn-backups/
    ├── auto/<timestamp>/            # tier 3 rolling snapshots (keep 14)
    └── autoheal.log
```

Boot storage: **Lexar NS100** SATA SSD.

## Chart files backup (local-only, NOT in git)

The licensed oeSENC chart files are backed up on this Windows host at:

```
openplotter/charts-backup/
 ├── pi-charts-20260824.tar        # full /home/pi/Charts (~1.2 GB, git-ignored)
 ├── ChartList.XML                 # licence/key file (copy for visibility)
 └── oeuSENC-UK-Frygga.XML         # licence/key file (copy for visibility)
```

**Why this matters:** the British Isles 2025 chart set is **expired**, so it may not be re-downloadable from the o-charts shop. If `/home/pi/Charts/oeuSENC-UK` is lost, this tarball is the only copy. The folder is in `.gitignore` (too large, licence-sensitive) — do not delete it and keep a second copy off this machine if possible.

Restore to the Pi:

```powershell
scp openplotter/charts-backup/pi-charts-20260824.tar pi@openplotter.local:/tmp/
ssh pi@openplotter.local "tar -C /home/pi -xf /tmp/pi-charts-20260824.tar && rm /tmp/pi-charts-20260824.tar"
```

Refresh the backup (run from repo root, with the Pi reachable):

```powershell
ssh pi@openplotter.local "tar -C /home/pi -cf - Charts" > openplotter/charts-backup/pi-charts-YYYYMMDD.tar
```

## Automatic snapshots and boot-time auto-heal (on the Pi)

`opencpn-autoheal.sh` (in this folder; installed as `/home/pi/opencpn-autoheal.sh`) defends against the unclean-power-off failure mode documented above (corrupted `opencpn.conf` / empty `chartlist.dat` → empty chart database that self-perpetuates).

Installed cron entries (user `pi`):

```
@reboot /home/pi/opencpn-autoheal.sh boot      # heal if corrupted, then snapshot
15 3 * * * /home/pi/opencpn-autoheal.sh snapshot   # daily snapshot at 03:15
```

How it works:

- **Health checks:** `opencpn.conf` must be ≥4 KB with the o-charts plugin section enabled and the British Isles chart set listed; `chartlist.dat` must be >64 bytes.
- **`snapshot`** saves both files to `/home/pi/opencpn-backups/auto/<timestamp>/` — but only when the current state is healthy, so a bad state is never snapshotted. Keeps the newest 14.
- **`heal`** (runs at every boot, before OpenCPN starts) restores any unhealthy file from the newest good snapshot. The corrupt config is kept as `opencpn.conf.corrupt-<timestamp>` for diagnosis. It refuses to touch files while OpenCPN is running.
- **`status`** prints the health checks and recent snapshots; log at `/home/pi/opencpn-backups/autoheal.log`.

Verify it is armed:

```bash
ssh pi@openplotter.local "/home/pi/opencpn-autoheal.sh status; crontab -l"
```

Tested 2026-08-24: simulated corrupt config + empty chart database were both detected and restored from snapshot.

## Wind health monitoring (NASA / ttyOP_4)

Intermittent apparent-wind failures are logged automatically on the Pi: **boot audit** (port ownership timeline) + **runtime monitor** (GPS fresh but wind missing). Default is **log-only** — no serial port access, no automatic restarts or config changes.

**Post-boot ingest stall (2026-08-30):** Root cause identified — SignalK serialport open sometimes leaves `ttyAMA4` without `4800 raw -echo` termios. **Fix:** `PRESERIALCOMMAND` via `preserial-rca.sh`. Full write-up: [Wind post-boot ingest stall](../docs/wind_post_boot_ingest_stall.md).

**Operational guides:** [Wind Health Monitoring](../docs/wind_health_monitoring.md) (install/monitor), [True Wind Setup](../docs/openplotter_true_wind_setup.md).

Quick install from repo root:

```powershell
# Wind ingest fix (required on new/rebuilt Pi with NASA wind on ttyOP_4)
scp openplotter/preserial-rca.sh openplotter/install-rca-experiments.sh pi@openplotter.local:/home/pi/
ssh pi@openplotter.local "sed -i 's/\r$//' /home/pi/preserial-rca.sh /home/pi/install-rca-experiments.sh && bash /home/pi/install-rca-experiments.sh"

# Wind health logging (optional)
scp openplotter/wind-boot-audit.sh openplotter/wind-health-monitor.py openplotter/install-wind-monitoring.sh openplotter/capture-wind-incident.sh openplotter/wire-sniff-wind.sh openplotter/enable-signalk-wind-debug.sh openplotter/restore-opencpn-config.py nasa-wind-simulator/scripts/wind-port-guard.py pi@openplotter.local:/home/pi/
ssh pi@openplotter.local "bash /home/pi/install-wind-monitoring.sh"
```

Pi logs: `/home/pi/wind-health/boot-audit.log`, `monitor.log`, `alerts.log`. Status: `python3 /home/pi/wind-health-monitor.py status`.

### True / apparent wind verification

OpenPlotter computes **true** wind (TWD/TWS) via Derived Data `groundWind`; the ESP32 displays **apparent** from NMEA and **true** from derived paths. See [True Wind Setup](../docs/openplotter_true_wind_setup.md) and [True Wind Validation](../nasa-wind-simulator/docs/true-wind-validation.md).

```bash
# Config + API consistency (apparent needs emulator/instrument; true needs GPS + heading)
python3 /home/pi/verify-true-wind.py

# Apparent wind only (60s MWV rate test)
bash /home/pi/verify-signalk-wind.sh
```

Pi fix scripts (run once after clone/deploy):

```bash
python3 /home/pi/fix-speed-wind-averaging.py      # windSpeedPath → speedOverGround
python3 /home/pi/fix-signalk-source-priorities.py # unblock Derived headingTrue
sudo systemctl restart signalk.service
```

## Safe config backup to this repo (read-only)

If you want OpenPlotter/SignalK config versioned in git **without affecting operation**, use:

```powershell
powershell -ExecutionPolicy Bypass -File openplotter/sync-config.ps1
```

This script is intentionally non-invasive:

- Uses SSH/SCP to **read files only** from the Pi
- Does **not** run `sudo`, restart services, or write to Pi storage
- Copies selected config files into:
  - `openplotter/live-config/current/`
  - `openplotter/live-config/snapshots/<timestamp>/`

Default target is `pi@openplotter.local`. Override when needed:

```powershell
powershell -ExecutionPolicy Bypass -File openplotter/sync-config.ps1 -HostName 10.0.2.107 -User pi
```

If SSH host keys changed (for example after reinstall/IP reuse), run one manual SSH login first to refresh trust, then run the sync script again.

Included files:

- `/home/pi/.openplotter/openplotter.conf`
- `/home/pi/.signalk/settings.json`
- `/home/pi/.signalk/plugin-config-data/derived-data.json`
- `/home/pi/.signalk/plugin-config-data/signalk-speed-wind-averaging.json`
- `/home/pi/.signalk/plugin-config-data/resources-provider.json`
- `/home/pi/.signalk/plugin-config-data/course-provider.json`
- `/home/pi/.opencpn/opencpn.conf`
- `/home/pi/.opencpn/chartlist.dat` (optional; skipped if missing or ≤64 bytes)
