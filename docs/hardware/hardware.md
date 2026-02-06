# OpenRemote Hardware

**Version:** 1.0  
**Date:** 2026-02-06  
**Status:** Active

## Overview

OpenRemote is built on the ESP32-S3 platform with a CrowPanel 5.79" e-paper display for marine instrument visualization. This document details the hardware components and specifications.

## Display

### CrowPanel 5.79" E-Paper Display

![OpenRemote Display](openremote.jpg)

The CrowPanel 5.79" e-paper display provides excellent sunlight readability and low power consumption, making it ideal for marine applications.

#### Specifications

| Parameter | Value |
|-----------|-------|
| **Model** | GDEY0579T93 |
| **Controller** | SSD1683 |
| **Resolution** | 792 × 272 pixels |
| **Display Size** | 5.79" diagonal |
| **Color Depth** | 1-bit (monochrome) |
| **Orientation** | Landscape (rotated 90° for portrait use) |
| **Interface** | SPI |
| **Update Method** | Partial updates supported |
| **Viewing Angle** | 180° |
| **Operating Temperature** | 0°C to 50°C |
| **Storage Temperature** | -20°C to 60°C |

#### Physical Dimensions

- **Active Area**: 792 × 272 pixels
- **Pixel Pitch**: ~0.187mm
- **Aspect Ratio**: ~2.91:1 (landscape)

#### Display Layout

The display is divided into three main sections:

| Section | Dimensions | Position | Content |
|---------|------------|----------|---------|
| **Wind Dial** | 272 × 272 | x: 0-272 | Wind direction and speed |
| **Speed/Stats** | 180 × 272 | x: 272-452 | SOG, MAX, AVG |
| **Navigation** | 340 × 272 | x: 452-792 | HDG, COG, Depth, DateTime |

#### Technical Details

- **Driver Library**: GxEPD2 (version 1.5.9)
- **Graphics Library**: LVGL 9.2.0
- **Buffer Size**: 26,928 bytes (792 × 272 / 8)
- **Partial Updates**: Supported for efficient refresh
- **Full Refresh**: Required periodically to prevent ghosting

#### Pin Connections

The display connects to the ESP32-S3 via SPI:

| Signal | ESP32-S3 Pin | Function |
|--------|--------------|----------|
| CS | GPIO 45 | Chip Select |
| DC | GPIO 46 | Data/Command |
| RST | GPIO 47 | Reset |
| BUSY | GPIO 48 | Busy Status |
| MOSI | GPIO 11 | SPI Data |
| SCK | GPIO 12 | SPI Clock |
| GND | GND | Ground |
| VCC | 3.3V | Power |

#### Power Consumption

- **Standby**: < 1mA
- **Active Refresh**: ~50-100mA (during update)
- **Display Hold**: 0mA (no power required to maintain image)

#### Display Features

- **Sunlight Readable**: Excellent contrast in direct sunlight
- **Low Power**: Only consumes power during refresh
- **Wide Viewing Angle**: 180° viewing angle
- **No Backlight Required**: Reflective display technology
- **Partial Updates**: Efficient updates for changing data
- **Ghosting Prevention**: Full refresh every N updates

## Microcontroller

### ESP32-S3-DevKitC-1

| Parameter | Value |
|-----------|-------|
| **MCU** | ESP32-S3 |
| **CPU** | Dual-core Xtensa LX7, 240MHz |
| **Flash** | 8MB |
| **PSRAM** | 8MB |
| **WiFi** | 802.11 b/g/n (2.4GHz) |
| **Bluetooth** | BLE 5.0 |
| **GPIO** | 45 pins |
| **SPI** | 3 × SPI interfaces |
| **USB** | USB-C (programming and power) |

#### Memory Usage

- **RAM Usage**: ~31% (101,428 bytes / 327,680 bytes)
- **Flash Usage**: ~50% (1,685,825 bytes / 3,342,336 bytes)
- **PSRAM**: Used for LVGL display buffers

## Server Requirements

### OpenPlotter (Raspberry Pi)

| Component | Specification |
|-----------|---------------|
| **Platform** | Raspberry Pi (any model) |
| **OS** | OpenPlotter (Raspberry Pi OS based) |
| **WiFi** | USB adapter recommended (RTL8811AU or similar) |
| **SignalK** | SignalK server running on port 3000 |
| **Network** | AP mode on `wlan1` (USB adapter) for ESP32 connectivity |

See [OpenPlotter Setup Guide](../openplotter/README.md) for detailed configuration.

## Power Supply

- **Input**: 5V via USB-C
- **Current**: ~100-200mA typical (display refresh dependent)
- **Power Management**: Deep sleep supported for extended battery operation

## Environmental Considerations

- **Operating Temperature**: 0°C to 50°C
- **Humidity**: Suitable for marine environments
- **Water Resistance**: Display panel is not waterproof (requires enclosure)
- **Vibration**: Suitable for marine vessel mounting

## Related Documentation

- [Display Manager Implementation](../../include/display_manager.h)
- [Display Configuration](../../include/config.h)
- [OpenPlotter Setup Guide](../openplotter/README.md)
- [EEZ Widget Binding Guide](eez_widget_binding_guide.md)
