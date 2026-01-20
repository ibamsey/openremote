/*******************************************************************************
 * Size: 14 px
 * Bpp: 4
 * Opts: --bpp 4 --size 14 --no-compress --font src\user\Oswald-SemiBold.ttf --symbols AVGMX --format lvgl
 ******************************************************************************/

#ifdef __has_include
    #if __has_include("lvgl.h")
        #ifndef LV_LVGL_H_INCLUDE_SIMPLE
            #define LV_LVGL_H_INCLUDE_SIMPLE
        #endif
    #endif
#endif

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
    #include "lvgl.h"
#else
    #include "lvgl.h"
#endif

#ifndef UI_FONT_OSWALD14_SEMI_BOLD
#define UI_FONT_OSWALD14_SEMI_BOLD 1
#endif

#if UI_FONT_OSWALD14_SEMI_BOLD

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+0041 "A" */
    0x0, 0x9f, 0xf2, 0x0, 0x0, 0xdf, 0xf5, 0x0,
    0x0, 0xff, 0xf8, 0x0, 0x3, 0xfb, 0xfb, 0x0,
    0x6, 0xf7, 0xef, 0x0, 0x9, 0xf5, 0xcf, 0x20,
    0xc, 0xf4, 0xaf, 0x50, 0xf, 0xff, 0xff, 0x80,
    0x3f, 0xe4, 0x7f, 0xb0, 0x6f, 0xb0, 0x2f, 0xe0,
    0x9f, 0x80, 0xf, 0xf2,

    /* U+0047 "G" */
    0x2, 0xcf, 0xfc, 0x30, 0xe, 0xfc, 0xbf, 0xe0,
    0x3f, 0xf1, 0xf, 0xf3, 0x4f, 0xf0, 0x8, 0x82,
    0x5f, 0xf0, 0x11, 0x10, 0x5f, 0xf0, 0xef, 0xf4,
    0x5f, 0xf0, 0x3d, 0xf4, 0x4f, 0xf0, 0xd, 0xf4,
    0x3f, 0xf1, 0xe, 0xf4, 0xe, 0xfd, 0xcf, 0xf4,
    0x3, 0xcf, 0xe7, 0xf4,

    /* U+004D "M" */
    0xf, 0xf8, 0x0, 0xcf, 0xb0, 0xff, 0xc0, 0xf,
    0xfb, 0xf, 0xff, 0x2, 0xff, 0xc0, 0xff, 0xf2,
    0x6f, 0xfc, 0x1f, 0xcf, 0x59, 0xee, 0xc1, 0xf9,
    0xe9, 0xda, 0xed, 0x1f, 0x9b, 0xdf, 0x7d, 0xd1,
    0xf9, 0x8f, 0xf4, 0xdd, 0x2f, 0x85, 0xff, 0x1d,
    0xe2, 0xf8, 0x2f, 0xe0, 0xce, 0x2f, 0x80, 0xeb,
    0xc, 0xe0,

    /* U+0056 "V" */
    0x9f, 0x60, 0x2f, 0xe6, 0xf9, 0x5, 0xfb, 0x3f,
    0xc0, 0x8f, 0x80, 0xfe, 0xa, 0xf5, 0xc, 0xf1,
    0xdf, 0x10, 0x9f, 0x4f, 0xe0, 0x6, 0xf9, 0xfb,
    0x0, 0x3f, 0xef, 0x80, 0x0, 0xff, 0xf5, 0x0,
    0xd, 0xff, 0x20, 0x0, 0xaf, 0xf0, 0x0,

    /* U+0058 "X" */
    0x9f, 0x90, 0x5f, 0x92, 0xff, 0xa, 0xf4, 0xb,
    0xf8, 0xfe, 0x0, 0x5f, 0xff, 0x80, 0x0, 0xef,
    0xf2, 0x0, 0xc, 0xfd, 0x0, 0x2, 0xff, 0xf1,
    0x0, 0x8f, 0xef, 0x80, 0xe, 0xf4, 0xfe, 0x5,
    0xfa, 0xc, 0xf5, 0xbf, 0x40, 0x5f, 0xc0
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 121, .box_w = 8, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 44, .adv_w = 128, .box_w = 8, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 88, .adv_w = 156, .box_w = 9, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 138, .adv_w = 117, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 177, .adv_w = 114, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint16_t unicode_list_0[] = {
    0x0, 0x6, 0xc, 0x15, 0x17
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 65, .range_length = 24, .glyph_id_start = 1,
        .unicode_list = unicode_list_0, .glyph_id_ofs_list = NULL, .list_length = 5, .type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Pair left and right glyphs for kerning*/
static const uint8_t kern_pair_glyph_ids[] =
{
    1, 2,
    1, 4,
    2, 4,
    3, 4,
    4, 1,
    4, 2,
    4, 3,
    5, 2
};

/* Kerning between the respective left and right glyphs
 * 4.4 format which needs to scaled with `kern_scale`*/
static const int8_t kern_pair_values[] =
{
    -2, -8, -2, -2, -8, -2, -2, -3
};

/*Collect the kern pair's data in one place*/
static const lv_font_fmt_txt_kern_pair_t kern_pairs =
{
    .glyph_ids = kern_pair_glyph_ids,
    .values = kern_pair_values,
    .pair_cnt = 8,
    .glyph_ids_size = 0
};

/*--------------------
 *  ALL CUSTOM DATA
 *--------------------*/

#if LVGL_VERSION_MAJOR == 8
/*Store all the custom data of the font*/
static  lv_font_fmt_txt_glyph_cache_t cache;
#endif

#if LVGL_VERSION_MAJOR >= 8
static const lv_font_fmt_txt_dsc_t font_dsc = {
#else
static lv_font_fmt_txt_dsc_t font_dsc = {
#endif
    .glyph_bitmap = glyph_bitmap,
    .glyph_dsc = glyph_dsc,
    .cmaps = cmaps,
    .kern_dsc = &kern_pairs,
    .kern_scale = 16,
    .cmap_num = 1,
    .bpp = 4,
    .kern_classes = 0,
    .bitmap_format = 0,
#if LVGL_VERSION_MAJOR == 8
    .cache = &cache
#endif
};



/*-----------------
 *  PUBLIC FONT
 *----------------*/

/*Initialize a public general font descriptor*/
#if LVGL_VERSION_MAJOR >= 8
const lv_font_t ui_font_oswald14_semi_bold = {
#else
lv_font_t ui_font_oswald14_semi_bold = {
#endif
    .get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt,    /*Function pointer to get glyph's data*/
    .get_glyph_bitmap = lv_font_get_bitmap_fmt_txt,    /*Function pointer to get glyph's bitmap*/
    .line_height = 11,          /*The maximum line height required by the font*/
    .base_line = 0,             /*Baseline measured from the bottom of the line*/
#if !(LVGL_VERSION_MAJOR == 6 && LVGL_VERSION_MINOR == 0)
    .subpx = LV_FONT_SUBPX_NONE,
#endif
#if LV_VERSION_CHECK(7, 4, 0) || LVGL_VERSION_MAJOR >= 8
    .underline_position = -1,
    .underline_thickness = 1,
#endif
    .dsc = &font_dsc,          /*The custom font data. Will be accessed by `get_glyph_bitmap/dsc` */
#if LV_VERSION_CHECK(8, 2, 0) || LVGL_VERSION_MAJOR >= 9
    .fallback = NULL,
#endif
    .user_data = NULL,
};



#endif /*#if UI_FONT_OSWALD14_SEMI_BOLD*/

