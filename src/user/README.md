# Screen Extensions

This directory contains custom screen extension code that allows you to add additional UI elements to your screens without modifying the main UI code.

## How it Works

The screen extension system works by calling a custom function from `main.cpp` after the UI is initialized. This allows you to add custom UI elements to any screen without modifying the generated UI code. The system adds elements directly to the main screen level, making them siblings of the main UI container, as if the code was written directly in `screens.c`.

## Files

- `screen_extensions.h` - Header file containing function declarations for screen extensions
- `screen_extensions.c` - Implementation file where you add your custom UI elements
- `README.md` - This documentation file

## Adding Custom Elements

To add custom elements to the main screen:

1. Open `screen_extensions.c`
2. Modify the `custom_screen_main_extensions()` function
3. Add your custom UI elements using the `main_screen_obj` parameter

### Example

```c
void custom_screen_main_extensions(lv_obj_t *main_screen_obj) {
    // Add elements directly to the main screen level
    // This makes them siblings of the main UI container (obj0)
    
    // Create a custom label
    lv_obj_t *my_label = lv_label_create(main_screen_obj);
    lv_obj_set_pos(my_label, 100, 100);
    lv_label_set_text(my_label, "My Custom Text");
    
    // Create a custom button
    lv_obj_t *my_button = lv_btn_create(main_screen_obj);
    lv_obj_set_pos(my_button, 200, 200);
    lv_obj_set_size(my_button, 100, 50);
    
    // Add more custom elements as needed...
    // All elements are added directly to the main screen level
}
```

## Accessing Extension Widgets

Extension widgets are stored internally in the screen extensions module and can be accessed through getter functions. This approach keeps the extension system completely independent from the main UI structure.

```c
// In your extension code, widgets are stored automatically
extension_wind_angle_widget = lv_label_create(main_screen_obj);

// From other parts of your code, access via getter function
lv_obj_t *wind_widget = get_extension_wind_angle_widget();
if (wind_widget != NULL) {
    lv_label_set_text(wind_widget, "New Text");
}
```

## Important Notes

- **Complete Independence**: The extension system works entirely without modifying any files in `src/ui/`
- **Dynamic Storage**: Extension widgets are stored internally and accessed via getter functions
- **No Structure Changes**: The `objects` structure in `screens.h` remains unchanged
- **Main Screen Level**: All custom elements are added directly to the main screen level
- **Preserved During Regeneration**: Changes to extension files are preserved when UI is regenerated
- **Safe Access**: Getter functions return NULL if widgets haven't been created yet
- **Full LVGL Access**: You can use all LVGL functions and access the `objects` structure for reference

## Adding Extensions for Other Screens

To add extensions for other screens, you would need to:

1. Add a new function declaration in `screen_extensions.h`
2. Implement the function in `screen_extensions.c`
3. Call the function from `main.cpp` after UI initialization, passing the appropriate screen object

For example, if you had a settings screen, you could add:
- `custom_screen_settings_extensions(lv_obj_t *settings_screen_obj)` in the header
- Implementation in the .c file
- Call it from `main.cpp` using `objects.settings` (if it exists in the objects structure)
