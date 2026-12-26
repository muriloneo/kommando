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

#include "lvgl.h"
#include "ui_events.h"
#include "ui_theme.h"
#include <stdbool.h>

/**
 * Bind platform callbacks before any other ui_panel_* call.
 *
 * @param cbs  Pointer to a statically-allocated ui_platform_cbs_t.
 *             The struct must remain valid for the lifetime of the UI.
 *             Pass NULL to clear (useful in unit tests).
 */
void ui_panel_init(const ui_platform_cbs_t *cbs);

/**
 * Build the full panel UI on the currently active screen.
 * Must be called while holding the LVGL port lock.
 *
 * @param disp  LVGL display handle returned by display_init().
 */
void ui_panel_build(lv_display_t *disp);

/** Home screen layouts the user can pick in the settings. Stored: keep the values. */
typedef enum {
    UI_LAYOUT_DAYLIGHT = 0,     /* 2 x 3 cards                       */
    UI_LAYOUT_SLIDE    = 1,     /* 6 bars filled to their brightness */
    UI_LAYOUT_GLASS    = 2,     /* 6 glass switches, own colours, dial */
    UI_LAYOUT_COUNT
} ui_layout_t;

/**
 * Pick the home screen layout. Before ui_panel_build() it only sets the choice;
 * afterwards it redraws, and needs the LVGL port lock. Unknown values are ignored.
 */
void ui_panel_set_layout(uint8_t layout);

/**
 * Open the settings screen, as holding the header or swiping up from the
 * bottom does. Must be called while holding the LVGL port lock.
 */
void ui_panel_show_settings(void);

/**
 * Switch the panel between the light and the dark night-mode colours.
 * Must be called while holding the LVGL port lock.
 *
 * @param night_on  true = enable night colour scheme.
 */
void ui_panel_set_night_mode(bool night_on);

/**
 * Show dimmer overlay for a tile (opened on long-press).
 */
void ui_panel_show_dimmer(int tile_id, const char *name, uint8_t level);

/**
 * Hide dimmer overlay.
 */
void ui_panel_hide_dimmer(void);

/**
 * Show/hide the full-screen connection overlay.
 *
 * @param connected    true = hide overlay, false = show overlay
 * @param status_text  Optional text shown while overlay is visible
 */
void ui_panel_set_connection_overlay(bool connected, const char *status_text);

/**
 * True when the UI is built and shows the panel as connected, so hiding the
 * overlay again would change nothing. Safe to call without the LVGL port lock.
 */
bool ui_panel_is_connected(void);

/**
 * Repaint one tile from s_tiles[]: colours, icon, name, state line and level.
 * Call it after changing a tile's fields, while holding the LVGL port lock.
 */
void ui_panel_refresh_tile(int tile_id);

/**
 * Apply a complete tile configuration and paint its visual state.
 *
 * Single entry point for setting a tile's state from the simulator,
 * Zigbee commands, or NVS reload.  Updates ui_tile_t fields AND
 * repaints the tile.
 *
 * @param tile_id    Tile index (0–5)
 * @param configured  false = show as empty/unconfigured placeholder
 * @param name       Display name (ignored when configured=false)
 * @param dimmable   true = holding the tile opens the dimmer
 * @param state      true = ON colour, false = OFF colour
 * @param level      Current dimmer level (0–100, informational)
 */
void ui_panel_apply_tile(int tile_id, bool configured, const char *name,
                         bool dimmable, bool state, uint8_t level);
