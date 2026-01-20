#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _objects_t {
    lv_obj_t *main;
    lv_obj_t *wind_display_container;
    lv_obj_t *awd_indicator;
    lv_obj_t *dial;
    lv_obj_t *ui_aws;
    lv_obj_t *obj0;
    lv_obj_t *ui_sog;
    lv_obj_t *obj1;
    // Phase 7: Extended display elements
    lv_obj_t *extended_container;
    lv_obj_t *ui_depth;
    lv_obj_t *ui_depth_label;
    lv_obj_t *ui_depth_unit;
    lv_obj_t *ui_cog;
    lv_obj_t *ui_cog_label;
    lv_obj_t *ui_heading;
    lv_obj_t *ui_heading_label;
    lv_obj_t *ui_status;
} objects_t;

extern objects_t objects;

enum ScreensEnum {
    SCREEN_ID_MAIN = 1,
};

void create_screen_main();
void tick_screen_main();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();


#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/