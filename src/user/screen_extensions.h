#ifndef SCREEN_EXTENSIONS_H
#define SCREEN_EXTENSIONS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Custom screen extension function for main screen
 * 
 * This function is called from main.cpp after UI initialization to allow
 * custom UI elements to be added to the main screen.
 * 
 * @param main_screen_obj The main screen object where custom elements can be added
 */
void custom_screen_main_extensions(lv_obj_t *main_screen_obj);


/**
 * @brief Get the extension indicator widget created by extensions
 * 
 * @return Pointer to the extension indicator widget, or NULL if not created
 */
lv_obj_t* get_extension_aws_display(void);

/**
 * @brief Get the apparent wind angle pointer (AWA)
 * 
 * @return Pointer to the AWA indicator section, or NULL if not created
 */
lv_scale_section_t* get_extension_awd_pointer(void);

/**
 * @brief Get the true wind direction pointer (TWD)
 * 
 * @return Pointer to the TWD indicator section, or NULL if not created
 */
lv_scale_section_t* get_extension_twd_pointer(void);

/**
 * @brief Safely get object dimensions with forced layout update
 * 
 * @param obj The LVGL object to measure
 * @param x Pointer to store x position (can be NULL)
 * @param y Pointer to store y position (can be NULL) 
 * @param width Pointer to store width (can be NULL)
 * @param height Pointer to store height (can be NULL)
 */
void get_object_dimensions(lv_obj_t* obj, lv_coord_t* x, lv_coord_t* y, lv_coord_t* width, lv_coord_t* height);


#ifdef __cplusplus
}
#endif

#endif /* SCREEN_EXTENSIONS_H */
