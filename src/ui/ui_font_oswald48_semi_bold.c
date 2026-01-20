/*******************************************************************************
 * Size: 14 px
 * Bpp: 4
 * Opts: --bpp 4 --size 14 --no-compress --font src\user\Oswald-SemiBold.ttf --symbols 0.123456789 --format lvgl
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

#ifndef UI_FONT_OSWALD48_SEMI_BOLD
#define UI_FONT_OSWALD48_SEMI_BOLD 1
#endif

#if UI_FONT_OSWALD48_SEMI_BOLD

/*-----------------
 *    BITMAPS
 *----------------*/

/*Store the image of the glyphs*/
static LV_ATTRIBUTE_LARGE_CONST const uint8_t glyph_bitmap[] = {
    /* U+002E "." */
    0x5f, 0xa5, 0xfa,

    /* U+0030 "0" */
    0x2, 0xcf, 0xe9, 0x0, 0xef, 0xef, 0xf7, 0x2f,
    0xf1, 0x7f, 0xc3, 0xff, 0x5, 0xfd, 0x3f, 0xf0,
    0x5f, 0xd3, 0xff, 0x5, 0xfd, 0x3f, 0xf0, 0x5f,
    0xd3, 0xff, 0x5, 0xfd, 0x2f, 0xf1, 0x7f, 0xc0,
    0xef, 0xef, 0xf7, 0x2, 0xcf, 0xe9, 0x0,

    /* U+0031 "1" */
    0x5, 0xef, 0x29, 0xff, 0xf2, 0x66, 0xff, 0x20,
    0xf, 0xf2, 0x0, 0xff, 0x20, 0xf, 0xf2, 0x0,
    0xff, 0x20, 0xf, 0xf2, 0x0, 0xff, 0x20, 0xf,
    0xf2, 0x0, 0xff, 0x20,

    /* U+0032 "2" */
    0x4, 0xdf, 0xe8, 0x1, 0xff, 0xdf, 0xf6, 0x5f,
    0xd0, 0x8f, 0xa5, 0xd9, 0x9, 0xf9, 0x0, 0x1,
    0xff, 0x40, 0x0, 0xbf, 0xa0, 0x0, 0x6f, 0xe1,
    0x0, 0x1f, 0xf4, 0x0, 0xb, 0xf9, 0x0, 0x5,
    0xff, 0xba, 0xa3, 0x6f, 0xff, 0xff, 0x60,

    /* U+0033 "3" */
    0x5, 0xdf, 0xe7, 0x2, 0xff, 0xbf, 0xf5, 0x7f,
    0xc0, 0x8f, 0x93, 0x75, 0x9, 0xf8, 0x0, 0x19,
    0xfe, 0x20, 0x2, 0xff, 0xc0, 0x0, 0x0, 0xcf,
    0x74, 0xa7, 0x8, 0xf9, 0x6f, 0xc0, 0x9f, 0x82,
    0xff, 0xdf, 0xf4, 0x5, 0xdf, 0xe6, 0x0,

    /* U+0034 "4" */
    0x0, 0xd, 0xfd, 0x0, 0x4, 0xff, 0xd0, 0x0,
    0xbe, 0xfd, 0x0, 0x2f, 0x8f, 0xd0, 0x9, 0xf3,
    0xfd, 0x0, 0xfa, 0x2f, 0xd0, 0x6f, 0x42, 0xfd,
    0x9, 0xff, 0xff, 0xff, 0x59, 0x9a, 0xff, 0x90,
    0x0, 0x2f, 0xd0, 0x0, 0x2, 0xfd, 0x0,

    /* U+0035 "5" */
    0x2f, 0xff, 0xff, 0x12, 0xfe, 0xdd, 0xd1, 0x2f,
    0x90, 0x0, 0x3, 0xfa, 0x78, 0x20, 0x3f, 0xff,
    0xff, 0x14, 0xfc, 0xb, 0xf6, 0x0, 0x0, 0x8f,
    0x82, 0x64, 0x7, 0xf8, 0x5f, 0xc0, 0x9f, 0x71,
    0xff, 0xae, 0xf2, 0x6, 0xef, 0xe6, 0x0,

    /* U+0036 "6" */
    0x3, 0xcf, 0xfa, 0x0, 0xdf, 0xbd, 0xf7, 0x2f,
    0xf0, 0x5d, 0x84, 0xff, 0x0, 0x0, 0x4f, 0xfc,
    0xfb, 0x14, 0xff, 0xbe, 0xf9, 0x4f, 0xf0, 0x6f,
    0xc4, 0xff, 0x5, 0xfd, 0x2f, 0xf0, 0x6f, 0xb0,
    0xdf, 0xbe, 0xf6, 0x2, 0xcf, 0xe8, 0x0,

    /* U+0037 "7" */
    0xbf, 0xff, 0xf7, 0x79, 0x9d, 0xf7, 0x0, 0xd,
    0xf3, 0x0, 0x1f, 0xf0, 0x0, 0x5f, 0xb0, 0x0,
    0x9f, 0x70, 0x0, 0xdf, 0x30, 0x1, 0xff, 0x0,
    0x6, 0xfb, 0x0, 0xa, 0xf7, 0x0, 0xe, 0xf3,
    0x0,

    /* U+0038 "8" */
    0x4, 0xdf, 0xe7, 0x0, 0xff, 0xaf, 0xf3, 0x3f,
    0xd0, 0xaf, 0x72, 0xfd, 0xb, 0xf5, 0xa, 0xfc,
    0xfd, 0x0, 0xaf, 0xff, 0xc0, 0x3f, 0xe0, 0xbf,
    0x76, 0xfb, 0x7, 0xfa, 0x5f, 0xc0, 0x9f, 0x91,
    0xff, 0x9e, 0xf4, 0x5, 0xdf, 0xe7, 0x0,

    /* U+0039 "9" */
    0x4, 0xdf, 0xe6, 0x1, 0xff, 0xae, 0xf4, 0x5f,
    0xd0, 0x9f, 0x96, 0xfc, 0x8, 0xfa, 0x5f, 0xe0,
    0xaf, 0xa1, 0xef, 0xff, 0xfa, 0x2, 0x88, 0xaf,
    0xa0, 0x0, 0x8, 0xfa, 0x3f, 0xc0, 0x9f, 0x81,
    0xff, 0xaf, 0xf4, 0x5, 0xdf, 0xe7, 0x0
};


/*---------------------
 *  GLYPH DESCRIPTION
 *--------------------*/

static const lv_font_fmt_txt_glyph_dsc_t glyph_dsc[] = {
    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0} /* id = 0 reserved */,
    {.bitmap_index = 0, .adv_w = 52, .box_w = 3, .box_h = 2, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 3, .adv_w = 122, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 42, .adv_w = 86, .box_w = 5, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 70, .adv_w = 113, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 109, .adv_w = 113, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 148, .adv_w = 115, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 187, .adv_w = 112, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 226, .adv_w = 119, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 265, .adv_w = 96, .box_w = 6, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 298, .adv_w = 116, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0},
    {.bitmap_index = 337, .adv_w = 119, .box_w = 7, .box_h = 11, .ofs_x = 0, .ofs_y = 0}
};

/*---------------------
 *  CHARACTER MAPPING
 *--------------------*/

static const uint8_t glyph_id_ofs_list_0[] = {
    0, 0, 1, 2, 3, 4, 5, 6,
    7, 8, 9, 10
};

/*Collect the unicode lists and glyph_id offsets*/
static const lv_font_fmt_txt_cmap_t cmaps[] =
{
    {
        .range_start = 46, .range_length = 12, .glyph_id_start = 1,
        .unicode_list = NULL, .glyph_id_ofs_list = glyph_id_ofs_list_0, .list_length = 12, .type = LV_FONT_FMT_TXT_CMAP_FORMAT0_FULL
    }
};

/*-----------------
 *    KERNING
 *----------------*/


/*Pair left and right glyphs for kerning*/
static const uint8_t kern_pair_glyph_ids[] =
{
    2, 9,
    3, 9,
    4, 6,
    6, 3,
    6, 9,
    7, 9,
    8, 3,
    8, 4,
    8, 9,
    8, 11,
    9, 6,
    10, 9,
    11, 9
};

/* Kerning between the respective left and right glyphs
 * 4.4 format which needs to scaled with `kern_scale`*/
static const int8_t kern_pair_values[] =
{
    -1, -1, -3, -3, -3, -3, -2, -2,
    -2, -2, -6, -3, -4
};

/*Collect the kern pair's data in one place*/
static const lv_font_fmt_txt_kern_pair_t kern_pairs =
{
    .glyph_ids = kern_pair_glyph_ids,
    .values = kern_pair_values,
    .pair_cnt = 13,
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
const lv_font_t ui_font_oswald48_semi_bold = {
#else
lv_font_t ui_font_oswald48_semi_bold = {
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



#endif /*#if UI_FONT_OSWALD48_SEMI_BOLD*/

