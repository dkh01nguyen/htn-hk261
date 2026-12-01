/**
 * @file ui_theme.h
 * @brief 5-Color design system and visual tokens for Smart Garden Display.
 */

#ifndef UI_THEME_H
#define UI_THEME_H

#include <lvgl.h>

// -- 5 Core System Colors (strictly compliant with PROMPTS.md) ---------
#define COL_CYAN          lv_color_hex(0x47F7FF) // #47F7FF: Accent / Temp Line Chart
#define COL_AQUAMARINE    lv_color_hex(0x47FFC9) // #47FFC9: Humidity Gauge / Normal
#define COL_SKY_BLUE      lv_color_hex(0x47BDFF) // #47BDFF: Light Gauge / Card Borders
#define COL_SKY_MUTED     lv_color_hex(0x47BDFF) // #47BDFF: Secondary Header / Borders
#define COL_DEEP_BLUE     lv_color_hex(0x0053FF) // #0053FF: Deep Blue Arc Track & Fill

// -- Backgrounds & Text Tokens -----------------------------------------
#define COL_SCREEN_BG     lv_color_hex(0x080C14) // Deep Obsidian Blue
#define COL_CARD_BG       lv_color_hex(0x111726) // Card widget background
#define COL_CARD_BORDER   lv_color_hex(0x1E2B45) // Subtle card border
#define COL_TEXT_LIGHT    lv_color_hex(0xEEF2F6) // Pure light text
#define COL_TEXT_MUTED    lv_color_hex(0x8C9AB0) // Secondary/dim text
#define COL_ALERT_WARN    lv_color_hex(0xFFB74D) // Warning Amber
#define COL_ALERT_ERR     lv_color_hex(0xFF5252) // Critical Alert Red

// -- Geometric Constraints ---------------------------------------------
#define WIDGET_RADIUS     20                     // Strict 20px radius requirement

#endif // UI_THEME_H
