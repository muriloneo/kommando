/*
 * lv_conf.h - LVGL configuration for the headless UI tests.
 * Anything not listed falls back to the LVGL defaults.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_DEPTH          16
#define LV_MEM_SIZE             (256U * 1024U)
#define LV_FONT_MONTSERRAT_14   1
#define LV_FONT_MONTSERRAT_24   1
#define LV_BUILD_EXAMPLES       0
#define LV_BUILD_DEMOS          0

/* Same feature cuts as firmware/sdkconfig, so these tests catch a cut too far. */
#define LV_USE_ANIMIMG                             0
#define LV_USE_ARCLABEL                            0
#define LV_USE_BUTTON                              0
#define LV_USE_BUTTONMATRIX                        0
#define LV_USE_CALENDAR                            0
#define LV_USE_CANVAS                              0
#define LV_USE_CHART                               0
#define LV_USE_CHECKBOX                            0
#define LV_USE_DROPDOWN                            0
#define LV_USE_IMAGE                               0
#define LV_USE_IMAGEBUTTON                         0
#define LV_USE_KEYBOARD                            0
#define LV_USE_LED                                 0
#define LV_USE_LINE                                0
#define LV_USE_LIST                                0
#define LV_USE_MENU                                0
#define LV_USE_MSGBOX                              0
#define LV_USE_ROLLER                              0
#define LV_USE_SCALE                               0
#define LV_USE_SPAN                                0
#define LV_USE_SPINBOX                             0
#define LV_USE_SWITCH                              0
#define LV_USE_TEXTAREA                            0
#define LV_USE_TABLE                               0
#define LV_USE_TABVIEW                             0
#define LV_USE_TILEVIEW                            0
#define LV_USE_WIN                                 0
#define LV_USE_THEME_SIMPLE                        0
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED          0
#define LV_DRAW_SW_SUPPORT_RGB565A8                0
#define LV_DRAW_SW_SUPPORT_RGB888                  0
#define LV_DRAW_SW_SUPPORT_XRGB8888                0
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED  0
#define LV_DRAW_SW_SUPPORT_L8                      0
#define LV_DRAW_SW_SUPPORT_AL88                    0
#define LV_DRAW_SW_SUPPORT_I1                      0

#endif
