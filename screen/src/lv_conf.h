/**
 * @file lv_conf.h
 * @brief Optimized LVGL 9 configuration for ESP32 Smart Garden Display.
 */

#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>

/*==================
 * COLOR SETTINGS
 *==================*/
#define LV_COLOR_FORMAT_DEFAULT  LV_COLOR_FORMAT_RGB565

/*==================
 * MEMORY SETTINGS
 *==================*/
#define LV_MEM_SIZE (32 * 1024)  /* 48KB for LVGL heap */

/*==================
 * STDLIB
 *==================*/
#define LV_USE_STDLIB_MALLOC  LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_STRING  LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_BUILTIN

/*==================
 * OS
 *==================*/
#define LV_USE_OS LV_OS_NONE

/*==================
 * DISPLAY
 *==================*/
#define LV_USE_REFR_DEBUG 0

/*==================
 * FONTS
 *==================*/
#define LV_FONT_MONTSERRAT_8   0
#define LV_FONT_MONTSERRAT_10  0
#define LV_FONT_MONTSERRAT_12  1   /* Small info text */
#define LV_FONT_MONTSERRAT_14  1   /* Default / titles */
#define LV_FONT_MONTSERRAT_16  1   /* Header */
#define LV_FONT_MONTSERRAT_18  0
#define LV_FONT_MONTSERRAT_20  1   /* Gauge values */
#define LV_FONT_MONTSERRAT_22  0
#define LV_FONT_MONTSERRAT_24  0
#define LV_FONT_DEFAULT        &lv_font_montserrat_14

/*==================
 * WIDGETS
 *==================*/
#define LV_USE_ARC        1   /* Active: Gauge arcs */
#define LV_USE_ARCLABEL   0
#define LV_USE_ANIMIMG    0
#define LV_USE_BAR        0
#define LV_USE_BUTTON     0
#define LV_USE_BUTTONMATRIX 0
#define LV_USE_CALENDAR   0
#define LV_USE_CANVAS     0
#define LV_USE_CHART      1   /* Active: 90s Temperature chart */
#define LV_USE_CHECKBOX   0
#define LV_USE_DROPDOWN   0
#define LV_USE_IMAGE      1
#define LV_USE_IMAGEBUTTON 0
#define LV_USE_KEYBOARD   0
#define LV_USE_LABEL      1   /* Active: Labels, titles, readings */
#define LV_USE_LED        0
#define LV_USE_LINE       1   /* Active: Divider lines */
#define LV_USE_LIST       0
#define LV_USE_LOTTIE     0
#define LV_USE_MENU       0
#define LV_USE_MSGBOX     0
#define LV_USE_ROLLER     0
#define LV_USE_SCALE      0
#define LV_USE_SLIDER     0
#define LV_USE_SPAN       0
#define LV_USE_SPINBOX    0
#define LV_USE_SPINNER    0
#define LV_USE_SWITCH     0
#define LV_USE_TEXTAREA   0
#define LV_USE_TABLE      0
#define LV_USE_TABVIEW    0
#define LV_USE_TILEVIEW   0
#define LV_USE_WIN        0

/*==================
 * LAYOUTS
 *==================*/
#define LV_USE_FLEX 1
#define LV_USE_GRID 0

/*==================
 * LOG
 *==================*/
#define LV_USE_LOG 0

/*==================
 * ASSERTS
 *==================*/
#define LV_USE_ASSERT_NULL          1
#define LV_USE_ASSERT_MALLOC        1
#define LV_USE_ASSERT_STYLE         0
#define LV_USE_ASSERT_MEM_INTEGRITY 0
#define LV_USE_ASSERT_OBJ           0

#endif /*LV_CONF_H*/
