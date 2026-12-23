/*
 * Copyright (C) 2026 Murilo Freire
 *
 * This file is part of Kommando firmware.
 *
 * Kommando firmware is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * Kommando firmware is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program. If not, see <https://www.gnu.org/licenses/>.
 *
 * ui_config.h — Platform-independent UI configuration for Kommando Panel.
 *
 * Safe to include in firmware (ESP32) and desktop simulator alike.
 * No ESP32 SDK headers, no RTOS headers required.
 */
#pragma once

/* ============================================================
   DISPLAY GEOMETRY
   ============================================================ */
#define LCD_H_RES              172   /* Horizontal resolution (pixels) */
#define LCD_V_RES              320   /* Vertical resolution (pixels)   */

/* ============================================================
   UI LAYOUT
   ============================================================ */
#define MAX_TILES              6     /* 2 columns × 3 rows             */
#define TILE_NAME_MAX_LEN      32    /* Max chars in friendly name     */

#define HEADER_HEIGHT_PX       34    /* Top bar height (px)            */
#define UI_EDGE_PX             6     /* Screen edge to content         */

/* Daylight layout: 2 x 3 cards */
#define UI_CARD_W              77
#define UI_CARD_H              88
#define UI_CARD_GAP            6
#define UI_CARD_RADIUS         18
#define UI_CARD_PAD            9
#define UI_CARD_PUCK           34    /* Round icon background          */

/* Slide layout: 6 bars. The fill always covers the icon, so its round end
   never needs clipping (LVGL would clip through a large temporary buffer). */
#define UI_BAR_W               160
#define UI_BAR_H               42
#define UI_BAR_GAP             5
#define UI_BAR_PUCK            32

/* Dimmer: the fill has the track's radius and a minimum height, for the same
   reason. A clipped fill needs up to 80 KB; the LVGL heap has 64. */
#define UI_SLIDER_W            96
#define UI_SLIDER_H            216
#define UI_SLIDER_RADIUS       32
#define UI_SLIDER_MIN_FILL     (2 * UI_SLIDER_RADIUS)   /* Fill height at 0 %  */
#define UI_SLIDER_MIN_VALUE    (-100 * UI_SLIDER_MIN_FILL / (UI_SLIDER_H - UI_SLIDER_MIN_FILL))

/* Glass layout: 6 grooves the size of the Slide bars, with a sliding button */
#define UI_GLASS_THUMB_W       50
#define UI_GLASS_THUMB_H       36
#define UI_GLASS_PAD           3     /* Groove edge to button          */
#define UI_GLASS_SLIDE_MS      200

/* Glass dimmer: a dial with ticks around it */
#define UI_DIAL_SIZE           160
#define UI_DIAL_TICKS          21    /* One per 5 %                    */
#define UI_DIAL_TICK_R         72    /* Inner end of a tick            */
#define UI_DIAL_TICK_LEN       6
#define UI_DIAL_ARC_PAD        13    /* Dial edge to the level arc     */
#define UI_DIAL_ARC_W          6
#define UI_DIAL_KNOB           108
#define UI_DIAL_FACE           72    /* Hollow with the number         */
#define UI_DIAL_DOT            7
#define UI_DIAL_DOT_R          45

/* Settings: a swipe up must start this close to the bottom edge */
#define UI_SWIPE_ZONE_PX       110
#define UI_HOLD_DRIFT_PX       20    /* A finger that moved more is not holding */

/* Styr Lab mark: 2x2 rounded tiles, the top right one lit.
   Loader sizes measured from the final reference in the logo chat. */
#define UI_MARK_TILES          4
#define UI_LOADER_TILE         35
#define UI_LOADER_GAP          7
#define UI_LOADER_RADIUS       9
#define UI_LOADER_STROKE       3
#define UI_LOADER_PERIOD_MS    2400  /* One full turn                  */
#define UI_LOGO_TILE           7
#define UI_LOGO_GAP            3
#define UI_LOGO_RADIUS         2
#define UI_LOGO_STROKE         1

/* ============================================================
   TIMING
   ============================================================ */
#define TILE_LONG_PRESS_MS       300    /* Long-press threshold → open dimmer  */
#define DIMMER_IDLE_TIMEOUT_MS   3500   /* Auto-close dimmer after idle (ms)   */
#define SETTINGS_IDLE_TIMEOUT_MS 20000  /* Auto-close settings after idle (ms) */

/* ============================================================
   PLATFORM-AGNOSTIC LOGGING
   On ESP32 the macros forward to ESP-IDF; on desktop they use printf.
   ============================================================ */
#ifdef ESP_PLATFORM
#  include "esp_log.h"
#  define UI_LOGI(tag, fmt, ...) ESP_LOGI(tag, fmt, ##__VA_ARGS__)
#  define UI_LOGD(tag, fmt, ...) ESP_LOGD(tag, fmt, ##__VA_ARGS__)
#  define UI_LOGW(tag, fmt, ...) ESP_LOGW(tag, fmt, ##__VA_ARGS__)
#else
#  include <stdio.h>
#  define UI_LOGI(tag, fmt, ...) printf("[I][%s] " fmt "\n", tag, ##__VA_ARGS__)
#  define UI_LOGD(tag, fmt, ...) /* suppressed in sim */
#  define UI_LOGW(tag, fmt, ...) printf("[W][%s] " fmt "\n", tag, ##__VA_ARGS__)
#endif
