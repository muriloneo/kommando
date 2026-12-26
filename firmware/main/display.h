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
 */
#pragma once

#include "esp_err.h"
#include "lvgl.h"

/**
 * Initialise the SPI LCD, I2C touch controller, and LVGL port.
 * Returns the LVGL display handle. Blocks until hardware is ready.
 * Must be called before any LVGL drawing.
 */
lv_display_t *display_init(void);

/** Shown after a deep sleep, and drawn just before it. */
#define DISPLAY_WAKE_TEXT "Waking up..."

/**
 * True when screen is fully active (not dimmed or sleeping).
 * The header and the settings swipe check it: there a touch only wakes.
 */
extern volatile bool g_screen_active;

/**
 * True when LCD is in hardware sleep state (SLPIN path).
 * Exposed to the UI through ui_platform_cbs_t.
 */
extern volatile bool g_screen_hw_sleeping;

/**
 * True once LVGL port has been initialized and is safe to lock.
 */
extern volatile bool g_lvgl_ready;

/* Use instead of lvgl_port_unlock() after changing the UI from a task other
 * than LVGL's own: it also wakes the LVGL task so the change is drawn at once. */
void display_ui_unlock(void);

/**
 * Make display_timeout_task() look at the last touch now, not at its next poll.
 * It lights a sleeping screen once the LCD is ready.
 */
void display_wake_timeout_task(void);

/**
 * Screen-timeout monitor task (long-running FreeRTOS task).
 * Dims the backlight after SCREEN_TIMEOUT_DEFAULT_SEC seconds of inactivity,
 * then turns off according to g_screen_timeout_sec / g_dim_level settings.
 *
 * arg: ignored
 */
void display_timeout_task(void *arg);
