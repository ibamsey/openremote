# RTL8811AU USB WiFi Adapter Driver Guide

**Version:** 1.0  
**Date:** 2026-01-26  
**Status:** Active

## Overview

This guide covers the installation, building, and management of the RTL8811AU driver for USB WiFi adapters (specifically the TP-Link AC600) on Raspberry Pi OS. The driver is required because the RTL8811AU chipset is not included in the standard Raspberry Pi OS kernel.

---

## Supported Hardware

**Tested and working:**
- **TP-Link AC600 Nano USB WiFi Adapter** (RTL8811AU chipset)
  - Model: Archer T2U Nano
  - USB ID: `2357:011e`
  - Speed: 600Mbps (2.4GHz + 5GHz dual-band)

**Compatible chipsets:**
- RTL8811AU
- RTL8812AU (uses same driver)

---

## Driver Source

The driver is built from the **aircrack-ng/rtl8812au** repository:

- **Repository:** https://github.com/aircrack-ng/rtl8812au
- **License:** GPL v2
- **DKMS Package Name:** `realtek-rtl88xxau`
- **DKMS Version:** `5.6.4.2~20230501`
- **Module Name:** `88XXau`

---

## Prerequisites

### System Requirements

- Raspberry Pi OS (Debian-based)
- Kernel headers matching the running kernel
- Build tools (gcc, make, etc.)
- DKMS (Dynamic Kernel Module Support)
- Git
- Internet connection (for downloading source code)

### Required Packages

```bash
sudo apt update
sudo apt install -y build-essential dkms git linux-headers-$(uname -r)
```

**Note:** `linux-headers-$(uname -r)` automatically installs headers for your current kernel version.

---

## Installation

### Quick Installation

Use the provided installation script:

```bash
# Copy scripts to Pi
scp openplotter/rtl8811au-*.sh pi@YOUR_PI_IP:/home/pi/
ssh pi@YOUR_PI_IP "chmod +x /home/pi/rtl8811au-*.sh"

# Run installation
ssh pi@YOUR_PI_IP "sudo /home/pi/rtl8811au-install.sh"
```

### Manual Installation

If you prefer to install manually:

```bash
# 1. Install dependencies
sudo apt update
sudo apt install -y build-essential dkms git linux-headers-$(uname -r)

# 2. Clone driver source
cd /tmp
git clone --depth 1 https://github.com/aircrack-ng/rtl8812au.git

# 3. Install via DKMS
cd rtl8812au
sudo dkms add .
sudo dkms build realtek-rtl88xxau/5.6.4.2~20230501
sudo dkms install realtek-rtl88xxau/5.6.4.2~20230501

# 4. Load the module
sudo modprobe 88XXau
```

---

## Build Process Details

### DKMS Build Process

DKMS (Dynamic Kernel Module Support) automatically rebuilds the driver when the kernel is updated. The build process:

1. **Source Location:** `/usr/src/realtek-rtl88xxau-5.6.4.2~20230501/`
2. **Build Location:** `/var/lib/dkms/realtek-rtl88xxau/5.6.4.2~20230501/`
3. **Module Location:** `/lib/modules/$(uname -r)/updates/dkms/88XXau.ko`

### Build Configuration

The driver uses the repository's `dkms.conf`:

```conf
PACKAGE_NAME="realtek-rtl88xxau"
PACKAGE_VERSION="5.6.4.2~20230501"
BUILT_MODULE_NAME[0]=88XXau
DEST_MODULE_LOCATION[0]="/updates"
MAKE="'make' -j$PROCS_NUM KVER=${kernelver} KSRC=/lib/modules/${kernelver}/build"
AUTOINSTALL="yes"
```

**Key settings:**
- `AUTOINSTALL="yes"`: Automatically rebuilds on kernel updates
- Parallel compilation: Uses `nproc` (up to 16 cores) for faster builds

### Build Time

Typical build times on Raspberry Pi:
- **Raspberry Pi 4 (4GB)**: ~5-10 minutes
- **Raspberry Pi 3B+**: ~15-20 minutes
- **Raspberry Pi Zero**: Not recommended (very slow)

---

## Verification

### Check Installation Status

```bash
# Check DKMS status
sudo dkms status | grep realtek-rtl88xxau

# Expected output:
# realtek-rtl88xxau, 5.6.4.2~20230501, 6.12.20+rpt-rpi-v8, aarch64: installed
```

### Check Module Loading

```bash
# Check if module is loaded
lsmod | grep 88XXau

# Check module details
modinfo 88XXau | grep -E 'version|description|author'
```

### Check USB Adapter Detection

```bash
# Check USB device
lsusb | grep -i rtl8811

# Expected output:
# Bus 001 Device 005: ID 2357:011e TP-Link AC600 wireless Realtek RTL8811AU [Archer T2U Nano]
```

### Check Network Interface

```bash
# Check network interface
nmcli device status | grep wlan1
ip link show wlan1

# Expected output shows wlan1 interface
```

### Use Verification Script

```bash
/home/pi/rtl8811au-verify.sh
```

---

## Troubleshooting

### Module Won't Load

**Symptom:** `modprobe 88XXau` fails or module doesn't appear in `lsmod`

**Solutions:**
1. Check kernel compatibility:
   ```bash
   uname -r
   sudo dkms status
   ```
2. Rebuild for current kernel:
   ```bash
   sudo dkms remove realtek-rtl88xxau/5.6.4.2~20230501 --all
   sudo dkms add /usr/src/realtek-rtl88xxau-5.6.4.2~20230501
   sudo dkms build realtek-rtl88xxau/5.6.4.2~20230501
   sudo dkms install realtek-rtl88xxau/5.6.4.2~20230501
   ```

### USB Adapter Not Detected

**Symptom:** `lsusb` doesn't show the adapter

**Solutions:**
1. Check USB connection (try different USB port)
2. Check USB power (use powered USB hub if needed)
3. Check dmesg for errors:
   ```bash
   dmesg | tail -20
   ```

### Interface Not Appearing

**Symptom:** USB adapter detected but no `wlan1` interface

**Solutions:**
1. Load the module:
   ```bash
   sudo modprobe 88XXau
   ```
2. Check if interface appears:
   ```bash
   ip link show
   ```
3. Restart NetworkManager:
   ```bash
   sudo systemctl restart NetworkManager
   ```

### Build Fails

**Symptom:** DKMS build errors

**Solutions:**
1. Ensure kernel headers match running kernel:
   ```bash
   uname -r
   dpkg -l | grep linux-headers-$(uname -r)
   ```
2. Install missing build dependencies:
   ```bash
   sudo apt install -y build-essential linux-headers-$(uname -r)
   ```
3. Check build logs:
   ```bash
   sudo dkms build realtek-rtl88xxau/5.6.4.2~20230501 -v
   ```

### Kernel Update Issues

**Symptom:** Driver stops working after kernel update

**Solution:** DKMS should auto-rebuild, but if it doesn't:
```bash
sudo dkms install realtek-rtl88xxau/5.6.4.2~20230501
sudo modprobe 88XXau
```

---

## Rollback

If you need to remove the driver and restore the system:

```bash
sudo /home/pi/rtl8811au-rollback.sh
```

Or manually:

```bash
# Remove DKMS module
sudo dkms remove realtek-rtl88xxau/5.6.4.2~20230501 --all

# Unload module
sudo modprobe -r 88XXau

# Remove source (optional)
sudo rm -rf /usr/src/realtek-rtl88xxau-5.6.4.2~20230501
```

---

## Maintenance

### After Kernel Updates

DKMS should automatically rebuild the driver. Verify after a kernel update:

```bash
# Check if rebuild is needed
sudo dkms status

# If status shows "built" but not "installed", install:
sudo dkms install realtek-rtl88xxau/5.6.4.2~20230501
```

### Updating Driver Version

To update to a newer driver version:

1. Remove old version:
   ```bash
   sudo dkms remove realtek-rtl88xxau/5.6.4.2~20230501 --all
   ```

2. Clone new version:
   ```bash
   cd /tmp
   git clone --depth 1 https://github.com/aircrack-ng/rtl8812au.git
   ```

3. Check new version in `dkms.conf`:
   ```bash
   cat rtl8812au/dkms.conf | grep PACKAGE_VERSION
   ```

4. Install new version:
   ```bash
   cd rtl8812au
   sudo dkms add .
   sudo dkms build realtek-rtl88xxau/NEW_VERSION
   sudo dkms install realtek-rtl88xxau/NEW_VERSION
   ```

---

## Driver Source Backup

The driver source is maintained in the upstream repository (aircrack-ng/rtl8812au). For this project:

- **Source repository:** https://github.com/aircrack-ng/rtl8812au
- **Commit used:** Latest from main branch (as of 2026-01-26)
- **Version tag:** `5.6.4.2~20230501` (from dkms.conf)

**Note:** We do not maintain a local copy of the driver source or binaries in this repository because:

1. **DKMS builds from source:** The driver is built dynamically by DKMS from source code stored in `/usr/src/`
2. **Kernel-specific binaries:** Compiled modules are kernel-specific and cannot be reused across different kernel versions
3. **Upstream maintenance:** The upstream repository is actively maintained and provides the latest stable version
4. **Reproducibility:** The installation scripts clone directly from the upstream repository, ensuring consistent installation

**Driver locations on Pi:**
- `/usr/src/realtek-rtl88xxau-5.6.4.2~20230501/` - Source code (required for DKMS, preserved by cleanup script)
- `/var/lib/dkms/realtek-rtl88xxau/5.6.4.2~20230501/` - Build artifacts (kernel-specific, auto-rebuilt on kernel updates)

If you need to archive a specific version for reproducibility:

```bash
# On Pi, after installation:
cd /usr/src/realtek-rtl88xxau-5.6.4.2~20230501
git log -1 --format="%H" > /tmp/driver-commit-hash.txt
cat /tmp/driver-commit-hash.txt
```

The commit hash can be used to checkout a specific version if needed for troubleshooting.

---

## References

- **Driver Repository:** https://github.com/aircrack-ng/rtl8812au
- **DKMS Documentation:** https://github.com/dell/dkms
- **Raspberry Pi Kernel Headers:** https://www.raspberrypi.com/documentation/computers/linux_kernel.html

---

## Related Documentation

- [WiFi Client Guide](wifi_client_guide.md) - ESP32 WiFi configuration
- [OpenPlotter Scripts README](../openplotter/README.md) - OpenPlotter helper scripts
