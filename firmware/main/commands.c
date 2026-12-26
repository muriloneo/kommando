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

#include "commands.h"
#include "commands_parse.h"
#include "commands_dedupe.h"
#include "tiles.h"
#include "ui/ui_state.h"
#include "backlight.h"
#include "ui/ui_panel.h"
#include "config.h"

#include <string.h>
#include "esp_log.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "lvgl.h"
#include "esp_lvgl_port.h"
#include "display.h"

static const char *TAG = "commands";

/* ---- Duplicate detection cache (pure-C, host-tested) ---- */
static cmd_dedupe_cache_t s_dedupe_cache;

/* ---- Icon string → glyph lookup table ---- */
typedef struct {
    const char *name;    /* String sent in the C: command */
    const char *symbol;  /* Glyph in ui_font_icons        */
} icon_entry_t;

/*
 * To add new icons: see tools/ui_fonts/ui_fonts.c. The names are part of the
 * C: command, so keep them in sync with the blueprint's tile_N_icon selector.
 */
static const icon_entry_t ICON_TABLE[] = {
    { "bulb",    UI_ICON_BULB    },
    { "lamp",    UI_ICON_LAMP    },
    { "strip",   UI_ICON_STRIP   },
    { "kitchen", UI_ICON_KITCHEN },
    { "sofa",    UI_ICON_SOFA    },
    { "bed",     UI_ICON_BED     },
    { "door",    UI_ICON_DOOR    },
    { "tv",      UI_ICON_TV      },
    { "fan",     UI_ICON_FAN     },
    { "plug",    UI_ICON_PLUG    },
    { "wifi",    UI_ICON_WIFI    },
    { "home",    UI_ICON_HOME    },
    { "power",   UI_ICON_POWER   },
    { "bell",    UI_ICON_BELL    },
    { "up",      UI_ICON_UP      },
    { "down",    UI_ICON_DOWN    },
    { "ok",      UI_ICON_OK      },
    { "close",   UI_ICON_CLOSE   },
    { "audio",   UI_ICON_AUDIO   },
};
static const int ICON_TABLE_SIZE = sizeof(ICON_TABLE) / sizeof(ICON_TABLE[0]);

static const char *resolve_icon(const char *icon_str)
{
    if (!icon_str) return UI_ICON_POWER;
    for (int i = 0; i < ICON_TABLE_SIZE; i++) {
        if (strcmp(icon_str, ICON_TABLE[i].name) == 0) {
            return ICON_TABLE[i].symbol;
        }
    }
    if (strstr(icon_str, "mdi:") == icon_str) {
        return UI_ICON_POWER; /* Generic fallback for MDI-style names */
    }
    return UI_ICON_POWER; /* Fallback                                   */
}

/* ============================================================
   COMMAND PROCESSING
   ============================================================ */

/* The LVGL task reads and toggles the tiles too, so write them under its lock.
 * Before LVGL is ready there is no such task, and no lock to take. */
static bool tiles_lock(void)
{
    return g_lvgl_ready && lvgl_port_lock(0);
}

static void tiles_unlock(bool locked, int id, bool redraw)
{
    if (!locked) return;
    if (redraw && s_tiles[id].tile != NULL) {
        ui_panel_refresh_tile(id);
        display_ui_unlock();
    } else {
        lvgl_port_unlock();
    }
}

static esp_err_t apply_configure(const parsed_cmd_t *p)
{
    const int id = p->tile_id;
    bool locked = tiles_lock();
    bool was_configured = s_tiles[id].configured;

    s_tiles[id].configured           = true;
    s_tiles[id].icon                 = resolve_icon(p->icon);
    s_tiles[id].dimmable             = false;
    s_tiles[id].level                = 0;
    s_tiles[id].suppress_next_click  = false;
    strncpy(s_tiles[id].name, p->name, TILE_NAME_MAX_LEN - 1);
    s_tiles[id].name[TILE_NAME_MAX_LEN - 1] = '\0';

    tiles_unlock(locked, id, true);

    ESP_LOGI(TAG, "Tile[%d] %s — icon='%s' name='%s'",
             id,
             was_configured ? "RECONFIGURED" : "CONFIGURED",
             p->icon, s_tiles[id].name);
    return ESP_OK;
}

static esp_err_t apply_set_state(const parsed_cmd_t *p)
{
    const int id = p->tile_id;
    bool locked = tiles_lock();
    if (!s_tiles[id].configured) {
        tiles_unlock(locked, id, false);
        ESP_LOGW(TAG, "CMD S: tile %d not yet configured — skipping", id);
        return ESP_OK;
    }

    bool old_state = s_tiles[id].state;
    s_tiles[id].state = p->state;

    /* HA echoes every tap back: redraw only when the state really changed */
    tiles_unlock(locked, id, old_state != p->state);

    ESP_LOGI(TAG, "Tile[%d] '%s' %s → %s",
             id, s_tiles[id].name,
             old_state ? "ON" : "OFF",
             p->state  ? "ON" : "OFF");
    return ESP_OK;
}

static esp_err_t apply_dimmer(const parsed_cmd_t *p)
{
    const int id = p->tile_id;
    bool locked = tiles_lock();
    s_tiles[id].dimmable = p->dimmer_enabled;
    s_tiles[id].level    = p->level;
    tiles_unlock(locked, id, true);

    ESP_LOGI(TAG, "Tile[%d] dimmer -> enabled=%d level=%d",
             id, s_tiles[id].dimmable ? 1 : 0, (int)s_tiles[id].level);
    return ESP_OK;
}

static esp_err_t apply_level(const parsed_cmd_t *p)
{
    const int id = p->tile_id;
    bool locked = tiles_lock();
    bool changed = s_tiles[id].level != p->level;
    s_tiles[id].level = p->level;

    /* Both layouts show the level on the tile */
    tiles_unlock(locked, id, changed);

    ESP_LOGI(TAG, "Tile[%d] level -> %d", id, (int)s_tiles[id].level);
    return ESP_OK;
}

esp_err_t process_ha_command(char *payload)
{
    ESP_LOGI(TAG, "CMD: [%s]", payload ? payload : "(null)");

    parsed_cmd_t parsed;
    cmd_parse_status_t st = parse_ha_command(payload, &parsed);
    if (st != CMD_PARSE_OK) {
        ESP_LOGW(TAG, "CMD: parse error: %s", cmd_parse_status_str(st));
        /* Out-of-configured-tiles is the only OK-to-ignore variant */
        return ESP_ERR_INVALID_ARG;
    }

    switch (parsed.kind) {
        case CMD_KIND_CONFIGURE: return apply_configure(&parsed);
        case CMD_KIND_SET_STATE: return apply_set_state(&parsed);
        case CMD_KIND_DIMMER:    return apply_dimmer(&parsed);
        case CMD_KIND_LEVEL:     return apply_level(&parsed);
        default:
            ESP_LOGW(TAG, "CMD: unknown kind");
            return ESP_ERR_INVALID_ARG;
    }
}

bool should_drop_duplicate_cfg(const char *payload)
{
    bool drop = cmd_dedupe_should_drop(&s_dedupe_cache, payload);
    if (drop) {
        /* Re-parse just to recover tile_id for the log line. Cheap; only
         * runs on actual duplicates. */
        parsed_cmd_t p;
        if (parse_ha_command(payload, &p) == CMD_PARSE_OK) {
            ESP_LOGW(TAG, "Duplicate C: for Tile[%d] — ignored", p.tile_id);
        }
    }
    return drop;
}

/* ============================================================
   NVS — TILE CONFIG
   ============================================================ */

void save_tile_to_nvs(int tile_index, const char *cmd_str)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) return;

    char key[16];
    snprintf(key, sizeof(key), NVS_KEY_TILE_FMT, tile_index);
    nvs_set_str(nvs, key, cmd_str);
    nvs_commit(nvs);
    nvs_close(nvs);
    ESP_LOGI(TAG, "NVS: tile[%d] saved", tile_index);
}

void load_tile_config_from_nvs(void)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        ESP_LOGW(TAG, "NVS: no saved tile config found");
        return;
    }

    for (int i = 0; i < MAX_TILES; i++) {
        char key[16];
        snprintf(key, sizeof(key), NVS_KEY_TILE_FMT, i);
        char buf[64];
        size_t len = sizeof(buf);
        if (nvs_get_str(nvs, key, buf, &len) == ESP_OK) {
            /* LVGL is not ready yet — process_ha_command guards against NULL tile */
            process_ha_command(buf);
            ESP_LOGI(TAG, "NVS: tile[%d] restored → %s", i, buf);
        }
    }
    nvs_close(nvs);
}

/* ============================================================
   NVS — DEVICE SETTINGS
   ============================================================ */

/* Forward-declared: set from zigbee.c or loaded by this function */
extern uint8_t  g_backlight_level;
extern uint16_t g_screen_timeout_sec;
extern uint8_t  g_dim_level;
extern bool     g_night_mode;
extern uint8_t  g_night_brightness;
extern bool     g_deep_sleep_enabled;
extern uint16_t g_sleep_timeout_sec;

void load_settings_from_nvs(void)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) return;

    uint8_t  u8;
    uint16_t u16;

    if (nvs_get_u8(nvs,  NVS_KEY_BACKLIGHT,      &u8)  == ESP_OK) g_backlight_level    = u8;
    if (nvs_get_u16(nvs, NVS_KEY_SCREEN_TIMEOUT,  &u16) == ESP_OK) g_screen_timeout_sec = u16;
    if (nvs_get_u8(nvs,  NVS_KEY_DIM_LEVEL,       &u8)  == ESP_OK) g_dim_level          = u8;
    if (nvs_get_u8(nvs,  NVS_KEY_NIGHT_MODE,      &u8)  == ESP_OK) g_night_mode         = (bool)u8;
    if (nvs_get_u8(nvs,  NVS_KEY_NIGHT_BL,        &u8)  == ESP_OK) g_night_brightness   = u8;
    if (nvs_get_u8(nvs,  NVS_KEY_DEEP_SLEEP_EN,   &u8)  == ESP_OK) g_deep_sleep_enabled = (bool)u8;
    if (nvs_get_u16(nvs, NVS_KEY_SLEEP_TIMEOUT,   &u16) == ESP_OK) g_sleep_timeout_sec  = u16;
    if (nvs_get_u8(nvs,  NVS_KEY_UI_LAYOUT,       &u8)  == ESP_OK) ui_panel_set_layout(u8);

    nvs_close(nvs);
    ESP_LOGI(TAG, "NVS: settings loaded (bl=%d, timeout=%ds, night=%d)",
             g_backlight_level, g_screen_timeout_sec, g_night_mode);
}

void save_setting_u8(const char *key, uint8_t value)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) return;
    nvs_set_u8(nvs, key, value);
    nvs_commit(nvs);
    nvs_close(nvs);
}

void save_setting_u16(const char *key, uint16_t value)
{
    nvs_handle_t nvs;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) return;
    nvs_set_u16(nvs, key, value);
    nvs_commit(nvs);
    nvs_close(nvs);
}
