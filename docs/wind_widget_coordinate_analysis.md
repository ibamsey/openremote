# Wind Widget Coordinate System Analysis

## Coordinate System Definitions

### UI Display (User's Reference)
- **0° = Up (12 o'clock)**, increases clockwise
- This is what the user sees on the screen

### LVGL Drawing System
- **0° = Right (3 o'clock)**, increases clockwise
- Used for `lv_draw_arc`, `lv_draw_line`, etc.

### Our System (Marine Wind Angles)
- **0° = Top (bow, 12 o'clock)**, increases clockwise
- 30° = starboard close-hauled
- 330° = port close-hauled

## Working Reference Point

**Pointer is CORRECT:**
- Uses: `lvgl_angle = (270 - our_angle)`
- When `our_angle = 0°`: `lvgl_angle = 270°` (LVGL top) = `0° UI` (up) ✓
- This is our **reference conversion** that works!

## Coordinate Mapping

From pointer (working):
- 0° our = 270° LVGL = 0° UI (up)
- 90° our = 180° LVGL = 90° UI (right)
- 180° our = 90° LVGL = 180° UI (down)
- 270° our = 0° LVGL = 270° UI (left)

## Current Issues Analysis

### Issue 1: Arc Position
**Expected:** Arc from 30° to 330° our system = 30° to 330° UI
**Actual:** Arc from 110° to 60° UI

**Calculation:**
- Using `(270 - angle)`: 30° our = 240° LVGL, 330° our = 300° LVGL
- Set: start=300° LVGL, end=240° LVGL
- Expected UI: 300° LVGL = 30° UI, 240° LVGL = 330° UI
- Actual UI: 110° to 60°

**Analysis:**
- 110° UI is 80° clockwise from expected 30° UI
- OR: 110° UI = 330° - 220° = might be a different calculation
- The arc might be using a different coordinate system or the calculation is wrong

### Issue 2: Label Position
**Expected:** 0° label at 0° UI (up)
**Actual:** 0° label at 270° UI (left)

**Calculation:**
- Using `(270 - angle)`: 0° our = 270° LVGL
- 270° LVGL should = 0° UI (up)
- But label appears at 270° UI (left)

**Analysis:**
- Labels use `lv_obj_set_pos()` which is in **widget coordinates**
- Arc uses `lv_draw_arc()` which is in **screen coordinates**
- Widget coordinates might have a different origin or rotation!
- The widget might be rotated or positioned differently

### Issue 3: Label Rotation
**Expected:** Labels upright (horizontal text)
**Actual:** Labels rotated +90° from correct

**Analysis:**
- Labels need rotation adjustment to be upright
- Current rotation: 0° (no rotation)
- Needed: -90° rotation to fix orientation

### Issue 4: Ticks Not Visible
**Analysis:**
- Ticks might be too small (1-2px width)
- Need to increase tick size

## Hypothesis

**Key Insight:** Labels are positioned in **widget-relative coordinates**, while arc/pointer are drawn in **screen-absolute coordinates**. The widget itself might have a coordinate system offset or the labels need a different conversion.

**Test Strategy:**
1. Draw reference markers at known angles to verify coordinate system
2. Test label positioning with different conversions
3. Verify widget coordinate system vs screen coordinate system
4. Test arc drawing with explicit angle values

## Solution Approach

1. **Arc:** Use `(270 - angle)` consistently, verify arc drawing logic
2. **Labels:** May need different conversion or coordinate adjustment
3. **Ticks:** Increase size, use same conversion as arc
4. **Label Rotation:** Apply -90° rotation to make labels upright
