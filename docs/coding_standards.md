# OpenRemote Coding Standards

**Version:** 1.0  
**Date:** 2026-02-06  
**Status:** Active

## Overview

This document defines coding standards and conventions for the OpenRemote project. All code contributions should follow these guidelines to ensure consistency, maintainability, and readability.

## File Header Requirements

All source files (`.cpp`, `.h`, `.c`) must include a standardized file header comment block at the top of the file, before any includes or code.

### Header Format

```cpp
/*
 * OpenRemote [Module Name]
 * 
 * [Brief one-line description of the file's purpose]
 * 
 * [Optional: Additional details about functionality, key features, or important notes]
 * 
 * [Optional: References to related documentation]
 * See docs/[guide].md for [purpose]
 * See docs/adr/[adr-number].md for [design decisions]
 * 
 * This file is part of OpenRemote.
 * Copyright (C) 2026 Ian Bamsey
 * 
 * OpenRemote is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * OpenRemote is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with OpenRemote. If not, see <https://www.gnu.org/licenses/>.
 */
```

### Header Components

1. **Project Name**: Always start with "OpenRemote"
2. **Module Name**: Descriptive name of the module/component (e.g., "WiFi Manager", "SignalK Client", "Instrument Data Handler")
3. **Brief Description**: One-line summary of the file's purpose
4. **Additional Details** (optional): 
   - Key features or capabilities
   - Important implementation notes
   - Thread safety considerations
   - Performance characteristics
5. **Documentation References** (optional):
   - Links to relevant guides
   - Architecture Decision Records (ADRs)
   - Design documents

### Header Examples

#### Implementation File (.cpp)

```cpp
/*
 * OpenRemote WiFi Manager Implementation
 * 
 * Handles WiFi connection, reconnection with exponential backoff,
 * BSSID-locked connections, and connection metrics tracking.
 * 
 * See docs/wifi_client_guide.md for configuration and troubleshooting.
 * See docs/adr/001-wifi-connection-strategy.md for design decisions.
 * 
 * This file is part of OpenRemote.
 * Copyright (C) 2026 Ian Bamsey
 * 
 * OpenRemote is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * OpenRemote is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with OpenRemote. If not, see <https://www.gnu.org/licenses/>.
 */
```

#### Header File (.h)

```cpp
/*
 * OpenRemote WiFi Manager Module
 * 
 * Handles WiFi connection, reconnection with exponential backoff,
 * BSSID-locked connections, and connection metrics tracking.
 * 
 * Configuration constants are in include/config.h.
 * See docs/wifi_client_guide.md for operational guide.
 * 
 * This file is part of OpenRemote.
 * Copyright (C) 2026 Ian Bamsey
 * 
 * OpenRemote is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * OpenRemote is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with OpenRemote. If not, see <https://www.gnu.org/licenses/>.
 */
```

#### Simple Module

```cpp
/*
 * OpenRemote Configuration
 * 
 * Central configuration file for all settings
 * 
 * This file is part of OpenRemote.
 * Copyright (C) 2026 Ian Bamsey
 * 
 * OpenRemote is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 * 
 * OpenRemote is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
 * GNU General Public License for more details.
 * 
 * You should have received a copy of the GNU General Public License
 * along with OpenRemote. If not, see <https://www.gnu.org/licenses/>.
 */
```

### Header Guidelines

- **Be concise**: Headers should be informative but not verbose
- **Be specific**: Describe what the file does, not general project information
- **Include references**: Link to relevant documentation when available
- **Consistent format**: Use the same structure across all files
- **No phase numbers**: Remove development phase references (e.g., "Phase 7") from headers

## Code Style

### Naming Conventions

- **Classes**: PascalCase (e.g., `WiFiManager`, `SignalKClient`)
- **Functions**: camelCase (e.g., `connect()`, `getRSSI()`)
- **Variables**: camelCase (e.g., `connectionState`, `lastUpdate`)
- **Constants**: UPPER_SNAKE_CASE (e.g., `WIFI_SSID`, `MAX_RETRIES`)
- **Private members**: Leading underscore (e.g., `_state`, `_ws_client`)
- **Macros**: UPPER_SNAKE_CASE (e.g., `DEFINE_WIDGET_GETTER`)

### Section Dividers

Use consistent section dividers for major code sections:

```cpp
// ============================================================================
// Section Name
// ============================================================================
```

### Comments

- **File headers**: Multi-line `/* */` blocks (see above)
- **Section dividers**: `// ============================================================================`
- **Inline comments**: `//` for brief explanations
- **Function comments**: Brief inline comments for complex logic
- **Avoid**: Redundant comments that just repeat the code

### Include Order

1. System includes (`<Arduino.h>`, `<WiFi.h>`, etc.)
2. Framework includes (`<lvgl.h>`, `<freertos/FreeRTOS.h>`, etc.)
3. Project includes (local headers)
4. Blank line before code

Example:
```cpp
#include <Arduino.h>
#include <WiFi.h>
#include <lvgl.h>

#include "config.h"
#include "wifi_manager.h"
```

## Thread Safety

- Document thread safety considerations in file headers when relevant
- Use FreeRTOS primitives (mutexes, queues) for thread-safe operations
- Never call LVGL functions from interrupt contexts or WebSocket callbacks
- Document which functions are thread-safe and which require specific contexts

## Memory Management

- Prefer stack allocation over heap allocation
- Use PROGMEM for constant strings to save RAM
- Document memory usage characteristics for large allocations
- Avoid dynamic allocation in hot paths

## Error Handling

- Use consistent error return patterns
- Log errors with appropriate severity levels
- Document error conditions in function headers
- Use DEBUG flags to control verbose error logging

## Documentation References

When referencing external documentation in code:

- Use relative paths: `docs/[filename].md`
- Be specific about what the documentation covers
- Link to ADRs for architectural decisions
- Link to guides for operational information

## EEZ Studio Compatibility

- **Never edit** files in `src/ui/` - these are regenerated by EEZ Studio
- **Always use** abstraction layers (widget getters) to reference EEZ widgets
- **Document** any dependencies on EEZ-generated code
- See [EEZ Widget Binding Guide](eez_widget_binding_guide.md) for details

## Related Documentation

- [EEZ Widget Binding Guide](eez_widget_binding_guide.md) - Adding widgets and bindings
- [WiFi Client Guide](wifi_client_guide.md) - WiFi configuration and troubleshooting
- [Overview](overview.md) - Project documentation index
