#ifndef EEZ_LVGL_UI_SCREENS_H
#define EEZ_LVGL_UI_SCREENS_H

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct _objects_t {
    lv_obj_t *main;
    lv_obj_t *sleep;
    lv_obj_t *speed_panel;
    lv_obj_t *obj0;
    lv_obj_t *obj1;
    lv_obj_t *obj2;
    lv_obj_t *ui_sog;
    lv_obj_t *ui_sog_max;
    lv_obj_t *ui_sog_avg;
    lv_obj_t *heading_panel;
    lv_obj_t *obj3;
    lv_obj_t *ui_cog;
    lv_obj_t *degrees;
    lv_obj_t *time_panel;
    lv_obj_t *ui_time;
    lv_obj_t *ui_date;
    lv_obj_t *ui_volts;
} objects_t;

extern objects_t objects;

enum ScreensEnum {
    SCREEN_ID_MAIN = 1,
    SCREEN_ID_SLEEP = 2,
};

void create_screen_main();
void tick_screen_main();

void create_screen_sleep();
void tick_screen_sleep();

void tick_screen_by_id(enum ScreensEnum screenId);
void tick_screen(int screen_index);

void create_screens();


#ifdef __cplusplus
}
#endif

#endif /*EEZ_LVGL_UI_SCREENS_H*/