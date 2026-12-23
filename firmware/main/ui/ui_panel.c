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
 * ui_panel.c — Pure LVGL UI layer.
 *
 * NO platform dependencies (no ESP32 SDK, no FreeRTOS, no Zigbee).
 * All interactions with the outside world go through the ui_platform_cbs_t
 * registered via ui_panel_init(). This makes the file compilable and
 * testable on any desktop host with an LVGL SDL2 backend (see simulator/).
 */

#include "ui_panel.h"
#include "ui_config.h"    /* dimensions, colors, timing constants     */
#include "ui_events.h"    /* ui_platform_cbs_t                        */
#include "ui_state.h"     /* s_tiles[], ui_tile_t                     */
#include "lvgl.h"
#include <stdio.h>        /* snprintf */
#include <string.h>       /* strncpy */

static const char *TAG = "ui_panel";

/* ============================================================
   PLATFORM CALLBACKS
   ============================================================ */

static const ui_platform_cbs_t *s_cbs = NULL;

static lv_point_t s_press_start;   /* where the current touch began */

static void press_start_cb(lv_event_t *e)
{
    lv_indev_get_point(lv_event_get_target(e), &s_press_start);
}

/* A finger on its way to a swipe is not holding whatever it started on */
static bool finger_drifted(void)
{
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    return LV_ABS(p.x - s_press_start.x) > UI_HOLD_DRIFT_PX ||
           LV_ABS(p.y - s_press_start.y) > UI_HOLD_DRIFT_PX;
}

void ui_panel_init(const ui_platform_cbs_t *cbs)
{
    s_cbs = cbs;

    /* LVGL 9 removed per-object long-press timing. Apply globally to all
     * registered input devices so every tile/dimmer trigger uses
     * TILE_LONG_PRESS_MS (dimming modal long-press behavior). */
    lv_indev_t *indev = lv_indev_get_next(NULL);
    while (indev != NULL) {
        lv_indev_set_long_press_time(indev, TILE_LONG_PRESS_MS);
        lv_indev_remove_event_cb_with_user_data(indev, press_start_cb, NULL);
        lv_indev_add_event_cb(indev, press_start_cb, LV_EVENT_PRESSED, NULL);
        indev = lv_indev_get_next(indev);
    }
}

static inline bool screen_is_active(void)
{
    return s_cbs && s_cbs->is_screen_active ? s_cbs->is_screen_active() : true;
}

static inline bool screen_is_hw_sleeping(void)
{
    return s_cbs && s_cbs->is_screen_hw_sleeping ? s_cbs->is_screen_hw_sleeping() : false;
}

static inline void notify_screen_touch(void)
{
    if (s_cbs && s_cbs->on_screen_touch) s_cbs->on_screen_touch();
}

/* ============================================================
   WIDGET HANDLES
   ============================================================ */

/* Everything is rebuilt when the colours or the layout change */
static lv_obj_t *s_home            = NULL;
static lv_obj_t *s_settings        = NULL;   /* exists only while open */
static lv_obj_t *s_dimmer_overlay  = NULL;
static lv_obj_t *s_dimmer_title    = NULL;
static lv_obj_t *s_dimmer_value    = NULL;
static lv_obj_t *s_dimmer_slider   = NULL;   /* an arc in the Glass layout */
static lv_obj_t *s_dimmer_grip     = NULL;   /* Glass: the dot on the knob */
static lv_obj_t *s_dimmer_icon     = NULL;   /* Glass: NULL                */
static int       s_dial_value      = 0;      /* what the ticks show        */
static lv_obj_t *s_conn_overlay    = NULL;
static lv_obj_t *s_conn_label      = NULL;
static lv_obj_t *s_loader_tiles[UI_MARK_TILES];
static int       s_dimmer_tile_id  = -1;
static bool      s_dimmer_is_panel = false;

static const ui_palette_t *s_pal = NULL;
static uint8_t s_layout     = UI_LAYOUT_DAYLIGHT;
static bool    s_night_mode = false;
static bool    s_connected  = false;
static char    s_conn_text[48] = "Connecting to Zigbee...";

static bool overlay_open(void)
{
    return s_settings || !s_connected ||
           !lv_obj_has_flag(s_dimmer_overlay, LV_OBJ_FLAG_HIDDEN);
}

/* ============================================================
   DIMMER IDLE TIMER  (pure LVGL — no FreeRTOS needed)
   ============================================================ */

static lv_timer_t *s_dimmer_idle_timer    = NULL;
static uint32_t    s_dimmer_last_activity = 0;

static void dimmer_idle_timer_cb(lv_timer_t *t)
{
    (void)t;
    if (!s_dimmer_overlay) return;
    if (lv_obj_has_flag(s_dimmer_overlay, LV_OBJ_FLAG_HIDDEN)) return;

    uint32_t now = lv_tick_get();
    if ((now - s_dimmer_last_activity) >= DIMMER_IDLE_TIMEOUT_MS) {
        ui_panel_hide_dimmer();
    }
}

static void dimmer_touch_activity(void)
{
    notify_screen_touch();
    s_dimmer_last_activity = lv_tick_get();
    if (!s_dimmer_idle_timer) {
        s_dimmer_idle_timer = lv_timer_create(dimmer_idle_timer_cb, 500, NULL);
    }
}

/* ============================================================
   BRIGHTNESS REPORT DEBOUNCE TIMER  (LVGL replaces FreeRTOS timer)
   ============================================================ */

static lv_timer_t *s_bl_report_timer = NULL;
static uint8_t     s_bl_pending_pct  = 100;

static void bl_report_timer_cb(lv_timer_t *t)
{
    lv_timer_delete(t);
    s_bl_report_timer = NULL;
    if (s_cbs && s_cbs->on_brightness_report) {
        s_cbs->on_brightness_report(s_bl_pending_pct);
    }
}

/* ============================================================
   TILE EVENT CALLBACK  (moved from tiles.c — pure LVGL + callbacks)
   ============================================================ */

static void tile_event_cb(lv_event_t *e)
{
    ui_tile_t *t = (ui_tile_t *)lv_event_get_user_data(e);
    if (!t) return;

    lv_event_code_t code = lv_event_get_code(e);
    if (code != LV_EVENT_CLICKED && code != LV_EVENT_LONG_PRESSED) return;

    /* Capture screen state BEFORE waking — the wake call may change it */
    bool was_active      = screen_is_active();
    bool was_hw_sleeping = screen_is_hw_sleeping();

    notify_screen_touch();

    /*
     * Wake behaviour:
     * - From DIMMED:       first touch only wakes; does NOT toggle.
     * - From SCREEN_SLEEP: allow the touch to both wake AND toggle.
     */
    if (!was_active && !was_hw_sleeping && code != LV_EVENT_LONG_PRESSED) {
        UI_LOGI(TAG, "Wake tap — tile action suppressed");
        return;
    }

    if (code == LV_EVENT_LONG_PRESSED) {
        if (finger_drifted()) return;
        if (!t->dimmable) {
            /* A slow press that woke a dimmed screen must not toggle on
             * release: by then the screen already counts as active. */
            if (!was_active && !was_hw_sleeping) t->suppress_next_click = true;
            UI_LOGI(TAG, "Tile[%d] hold ignored: not dimmable", t->id);
            return;
        }
        t->suppress_next_click = true;
        ui_panel_show_dimmer(t->id, t->name, t->level);
        if (s_cbs && s_cbs->on_tile_hold) s_cbs->on_tile_hold(t->id, t->level);
        UI_LOGI(TAG, "Tile[%d] hold → open dimmer (level=%u)", t->id, t->level);
        return;
    }

    /* Click path */
    if (t->suppress_next_click) {
        t->suppress_next_click = false;
        UI_LOGD(TAG, "Tile[%d] click suppressed after long press", t->id);
        return;
    }

    bool old_state = t->state;
    t->state = !t->state;

    ui_panel_refresh_tile(t->id);

    UI_LOGI(TAG, "Tile[%d] '%s' %s → %s",
             t->id,
             t->configured ? t->name : "(unconfigured)",
             old_state ? "ON" : "OFF",
             t->state  ? "ON" : "OFF");

    if (s_cbs && s_cbs->on_tile_tap) s_cbs->on_tile_tap(t->id, t->state);
}

/* ============================================================
   OTHER EVENT CALLBACKS
   ============================================================ */

/* A point on the dial for a value of 0-100: 270 degrees, open at the bottom */
static lv_point_t dial_point(int value, int radius)
{
    int deg = 135 + 270 * value / 100;
    return (lv_point_t){ (radius * lv_trigo_cos((int16_t)deg)) / LV_TRIGO_SIN_MAX,
                         (radius * lv_trigo_sin((int16_t)deg)) / LV_TRIGO_SIN_MAX };
}

static lv_point_t dial_center(void)
{
    lv_area_t a;
    lv_obj_get_coords(s_dimmer_slider, &a);
    return (lv_point_t){ (a.x1 + a.x2 + 1) / 2, (a.y1 + a.y2 + 1) / 2 };
}

static int dial_ticks_lit(int value)
{
    return value ? value * (UI_DIAL_TICKS - 1) / 100 + 1 : 0;
}

static void dial_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_point_t c = dial_center();
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.width = 2;
    for (int i = 0; i < UI_DIAL_TICKS; i++) {
        int value = i * 100 / (UI_DIAL_TICKS - 1);
        lv_point_t in  = dial_point(value, UI_DIAL_TICK_R);
        lv_point_t out = dial_point(value, UI_DIAL_TICK_R + UI_DIAL_TICK_LEN);
        line.color = i < dial_ticks_lit(s_dial_value) ? s_pal->accent : s_pal->line;
        line.p1.x = c.x + in.x;   line.p1.y = c.y + in.y;
        line.p2.x = c.x + out.x;  line.p2.y = c.y + out.y;
        lv_draw_line(layer, &line);
    }
}

static void dial_paint(int value)
{
    lv_label_set_text_fmt(s_dimmer_value, "%d", value);
    lv_point_t p = dial_point(value, UI_DIAL_DOT_R);
    lv_obj_align(s_dimmer_grip, LV_ALIGN_CENTER, p.x, p.y);

    /* The arc redraws itself; of the ticks only those that changed */
    int from = dial_ticks_lit(s_dial_value), to = dial_ticks_lit(value);
    s_dial_value = value;
    lv_point_t c = dial_center();
    for (int i = LV_MIN(from, to); i < LV_MAX(from, to); i++) {
        lv_point_t t = dial_point(i * 100 / (UI_DIAL_TICKS - 1), UI_DIAL_TICK_R + UI_DIAL_TICK_LEN / 2);
        lv_area_t a = { c.x + t.x - UI_DIAL_TICK_LEN, c.y + t.y - UI_DIAL_TICK_LEN,
                        c.x + t.x + UI_DIAL_TICK_LEN, c.y + t.y + UI_DIAL_TICK_LEN };
        lv_obj_invalidate_area(s_dimmer_slider, &a);
    }
}

/* Value text, fill colour and the grip that rides on top of the fill */
static void dimmer_paint(int value)
{
    if (s_pal->glass) {
        dial_paint(value);
        return;
    }
    lv_label_set_text_fmt(s_dimmer_value, "%d%%", value);
    lv_obj_set_style_bg_color(s_dimmer_slider, value ? s_pal->accent : s_pal->icon,
                              LV_PART_INDICATOR);
    int fill = UI_SLIDER_MIN_FILL + (UI_SLIDER_H - UI_SLIDER_MIN_FILL) * value / 100;
    lv_obj_set_y(s_dimmer_grip, UI_SLIDER_H - fill + 8);
}

static void dimmer_open(const char *title, const char *icon, int value)
{
    lv_label_set_text(s_dimmer_title, title);
    if (s_pal->glass) {
        lv_arc_set_value(s_dimmer_slider, value);
    } else {
        lv_label_set_text(s_dimmer_icon, icon);
        lv_slider_set_value(s_dimmer_slider, value, LV_ANIM_OFF);
    }
    dimmer_paint(value);
    dimmer_touch_activity();
    lv_obj_remove_flag(s_dimmer_overlay, LV_OBJ_FLAG_HIDDEN);
}

static void dimmer_slider_event_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED) return;
    if (!s_dimmer_slider || s_dimmer_tile_id < 0) return;

    /* Below 0 is the part of the track under the minimum fill */
    int value = s_pal->glass ? lv_arc_get_value(s_dimmer_slider)
                             : lv_slider_get_value(s_dimmer_slider);
    if (value < 0) {
        value = 0;
        lv_slider_set_value(s_dimmer_slider, 0, LV_ANIM_OFF);
    }
    dimmer_paint(value);
    dimmer_touch_activity();

    if (s_dimmer_is_panel) {
        /* Apply hardware brightness immediately for smooth feedback */
        s_bl_pending_pct = (uint8_t)value;
        if (s_cbs && s_cbs->on_brightness_apply) {
            s_cbs->on_brightness_apply(s_bl_pending_pct);
        }

        /* Debounce network report with a 150 ms LVGL timer */
        if (s_bl_report_timer) {
            lv_timer_reset(s_bl_report_timer);
        } else {
            s_bl_report_timer = lv_timer_create(bl_report_timer_cb, 150, NULL);
            lv_timer_set_repeat_count(s_bl_report_timer, 1);
        }
    } else {
        /* Tile dimmer — forward to platform immediately */
        if (s_cbs && s_cbs->on_dim_change) {
            s_cbs->on_dim_change(s_dimmer_tile_id, (uint8_t)value);
        }
        ui_panel_refresh_tile(s_dimmer_tile_id);   /* the tile shows its level */
    }
}

static void dimmer_overlay_click_cb(lv_event_t *e)
{
    (void)e;
    ui_panel_hide_dimmer();
}

static void header_click_cb(lv_event_t *e)
{
    (void)e;

    bool was_active = screen_is_active();
    notify_screen_touch();

    /* If waking from sleep/dim, suppress the brightness panel open */
    if (!was_active) return;

    /* Query current brightness via platform callback (0–100%) */
    int level_pct = s_cbs && s_cbs->get_backlight_pct
                    ? s_cbs->get_backlight_pct()
                    : 100;
    if (level_pct < 0)   level_pct = 0;
    if (level_pct > 100) level_pct = 100;

    s_dimmer_is_panel = true;
    s_dimmer_tile_id  = 0;   /* unused in panel mode */
    dimmer_open("Brightness", UI_ICON_SUN, level_pct);
}

static void global_touch_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING || code == LV_EVENT_CLICKED) {
        notify_screen_touch();
    }
}

/* ============================================================
   SETTINGS  (hold the header, or swipe up from the bottom edge)
   ============================================================ */

static lv_timer_t *s_settings_timer = NULL;
static lv_obj_t   *s_layout_card[UI_LAYOUT_COUNT];
static const char *const LAYOUT_NAME[UI_LAYOUT_COUNT] = { "Daylight", "Slide", "Glass" };

/* Safe from the settings' own events: the objects go once the event is over */
static void settings_close(void)
{
    if (!s_settings) return;
    lv_obj_add_flag(s_settings, LV_OBJ_FLAG_HIDDEN);
    lv_obj_delete_async(s_settings);
    s_settings = NULL;
    if (s_settings_timer) {
        lv_timer_delete(s_settings_timer);
        s_settings_timer = NULL;
    }
}

static void settings_timer_cb(lv_timer_t *t)
{
    (void)t;
    settings_close();
}

static void settings_done_cb(lv_event_t *e)
{
    (void)e;
    notify_screen_touch();
    settings_close();
}

static void settings_mark_layout(void)
{
    for (int i = 0; i < UI_LAYOUT_COUNT; i++) {
        lv_obj_set_style_border_color(s_layout_card[i],
            i == s_layout ? s_pal->accent : s_pal->card, LV_PART_MAIN);
        lv_obj_set_style_text_color(lv_obj_get_child(s_layout_card[i], 0),
            i == s_layout ? s_pal->text : s_pal->muted, LV_PART_MAIN);
    }
}

static void settings_layout_cb(lv_event_t *e)
{
    bool was_active = screen_is_active();
    notify_screen_touch();
    lv_timer_reset(s_settings_timer);
    if (!was_active) return;   /* this touch only wakes the screen */

    uint8_t layout = (uint8_t)(uintptr_t)lv_event_get_user_data(e);
    if (layout == s_layout) return;
    ui_panel_set_layout(layout);   /* opens the settings again in the new colours */
    if (s_cbs && s_cbs->on_layout_change) s_cbs->on_layout_change(layout);
    UI_LOGI(TAG, "Layout -> %s", LAYOUT_NAME[layout]);
}

/* Small drawing of a layout in its own colours: the first and fourth light are on */
static void settings_preview(lv_obj_t *card, int layout)
{
    const ui_palette_t *p = ui_theme_palette(layout == UI_LAYOUT_GLASS, s_night_mode);
    for (int i = 0; i < MAX_TILES; i++) {
        bool on = i == 0 || i == 3;
        int y = 5 + i * 8;
        if (layout == UI_LAYOUT_DAYLIGHT) {
            ui_theme_box(card, 10 + (i & 1) * 20, 5 + (i / 2) * 16, 17, 13, on ? p->accent : p->puck, 4);
            continue;
        }
        ui_theme_box(card, 10, y, 37, 6, p->puck, 3);
        if (layout == UI_LAYOUT_SLIDE) {
            if (on) ui_theme_box(card, 10, y, i ? 19 : 29, 6, p->accent, 3);
        } else {
            ui_theme_box(card, on ? 35 : 10, y, 12, 6, on ? p->accent : p->icon, 3);
        }
    }
}

static lv_obj_t *build_screen(void)
{
    return ui_theme_box(lv_screen_active(), 0, 0, LCD_H_RES, LCD_V_RES, s_pal->bg, 0);
}

static void build_done_button(lv_obj_t *parent, lv_event_cb_t cb)
{
    lv_obj_t *done = ui_theme_box(parent, UI_EDGE_PX, 268, UI_BAR_W, 44, s_pal->accent, 22);
    if (s_pal->glass) ui_theme_raise(done, s_pal, 6);
    lv_obj_add_flag(done, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(done, cb, LV_EVENT_CLICKED, NULL);
    ui_theme_label(done, 0, 13, UI_BAR_W, &ui_font_14, s_pal->on_text, LV_TEXT_ALIGN_CENTER, "Done");
}

void ui_panel_show_settings(void)
{
    if (!s_home || overlay_open()) return;

    s_settings = build_screen();
    lv_obj_add_flag(s_settings, LV_OBJ_FLAG_CLICKABLE);   /* keeps touches off the tiles */
    ui_theme_label(s_settings, 14, 12, 144, &ui_font_18, s_pal->text, LV_TEXT_ALIGN_LEFT, "Settings");
    ui_theme_label(s_settings, 14, 42, 144, &ui_font_14, s_pal->muted, LV_TEXT_ALIGN_LEFT, "Home screen");

    for (int i = 0; i < UI_LAYOUT_COUNT; i++) {
        lv_obj_t *card = ui_theme_box(s_settings, UI_EDGE_PX, 66 + i * 65,
                                      UI_BAR_W, 59, s_pal->card, UI_CARD_RADIUS);
        if (s_pal->glass) ui_theme_raise(card, s_pal, 6);
        lv_obj_set_style_border_width(card, 2, LV_PART_MAIN);
        lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(card, settings_layout_cb, LV_EVENT_CLICKED, (void *)(uintptr_t)i);
        ui_theme_label(card, 62, 19, 90, &ui_font_14, s_pal->text,
                       LV_TEXT_ALIGN_LEFT, LAYOUT_NAME[i]);   /* child 0: see settings_mark_layout() */
        settings_preview(card, i);
        s_layout_card[i] = card;
    }
    settings_mark_layout();

    build_done_button(s_settings, settings_done_cb);

    s_settings_timer = lv_timer_create(settings_timer_cb, SETTINGS_IDLE_TIMEOUT_MS, NULL);
}

static void header_hold_cb(lv_event_t *e)
{
    (void)e;
    if (finger_drifted()) return;
    bool was_active = screen_is_active();
    notify_screen_touch();
    lv_indev_wait_release(lv_indev_active());   /* no click when the finger lifts */
    if (was_active) ui_panel_show_settings();
}

static void swipe_cb(lv_event_t *e)
{
    (void)e;
    lv_indev_t *indev = lv_indev_active();
    lv_dir_t dir = lv_indev_get_gesture_dir(indev);

    if (s_settings && dir == LV_DIR_BOTTOM) {
        lv_indev_wait_release(indev);
        settings_close();
        return;
    }
    if (dir != LV_DIR_TOP || overlay_open()) return;
    if (s_press_start.y < LCD_V_RES - UI_SWIPE_ZONE_PX) return;

    bool was_active = screen_is_active();
    notify_screen_touch();
    lv_indev_wait_release(indev);   /* the tile under the finger must not toggle */
    if (was_active) ui_panel_show_settings();
}

/* ============================================================
   LOADER  (Styr Lab mark: the light travels clockwise with a fading tail)
   ============================================================ */

#define LOADER_STEP  256                              /* time units per tile */
#define LOADER_TURN  (LOADER_STEP * UI_MARK_TILES)

static void loader_anim_cb(void *var, int32_t now)
{
    (void)var;
    for (int i = 0; i < UI_MARK_TILES; i++) {
        /* Time since the light reached this tile: rise for the last step
         * before it, fade over the two after it. Seamless when it wraps. */
        int32_t t = (now - i * LOADER_STEP + LOADER_TURN) % LOADER_TURN;
        int32_t v = 0;
        if (t < 2 * LOADER_STEP)              v = 1024 - t * 2;
        else if (t >= LOADER_TURN - LOADER_STEP) v = (t - (LOADER_TURN - LOADER_STEP)) * 4;
        v = (v * v / 1024) * (3 * 1024 - 2 * v) / 1024;   /* smoothstep */
        ui_theme_light_mark_tile(s_loader_tiles[i], s_pal, (lv_opa_t)LV_MIN(v / 4, 255));
    }
}

static void loader_start(void)
{
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, s_loader_tiles);
    lv_anim_set_exec_cb(&a, loader_anim_cb);
    lv_anim_set_values(&a, 0, LOADER_TURN);
    lv_anim_set_duration(&a, UI_LOADER_PERIOD_MS);
    lv_anim_set_repeat_count(&a, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&a);
}

/* ============================================================
   PUBLIC API
   ============================================================ */

void ui_panel_apply_tile(int tile_id, bool configured, const char *name,
                         bool dimmable, bool state, uint8_t level)
{
    if (tile_id < 0 || tile_id >= MAX_TILES) return;
    ui_tile_t *t = &s_tiles[tile_id];

    /* --- Update logical state --- */
    t->configured = configured;
    t->dimmable   = dimmable;
    t->state      = state;
    t->level      = level;
    if (name && configured) {
        strncpy(t->name, name, TILE_NAME_MAX_LEN - 1);
        t->name[TILE_NAME_MAX_LEN - 1] = '\0';
    }

    ui_panel_refresh_tile(tile_id);
}

static void thumb_anim_cb(void *var, int32_t x)
{
    lv_obj_set_x(var, x);
}

/* The button slides to the right when ON; the text takes the free side */
static void glass_refresh_tile(const ui_tile_t *t, bool shown)
{
    const bool on = t->state;
    lv_obj_set_style_bg_opa(t->tile, shown ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_outline_width(t->tile, shown ? 0 : 2, LV_PART_MAIN);
    lv_obj_set_style_shadow_opa(t->tile, shown ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_text_color(t->icon_label, on ? s_pal->accent : s_pal->icon, LV_PART_MAIN);
    lv_obj_set_style_text_color(t->name_label, shown ? s_pal->text : s_pal->muted, LV_PART_MAIN);

    int text_x = !shown || on ? 15 : UI_GLASS_THUMB_W + 11;
    lv_obj_set_pos(t->name_label, text_x, t->configured ? 5 : 13);
    lv_obj_set_width(t->name_label, shown ? 86 : UI_BAR_W - 30);
    lv_obj_set_style_text_align(t->name_label,
        shown ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    lv_obj_set_x(t->state_label, text_x);

    int32_t from = lv_obj_get_style_x(t->icon_label, LV_PART_MAIN);
    int32_t to   = on ? UI_BAR_W - UI_GLASS_PAD - UI_GLASS_THUMB_W : UI_GLASS_PAD;
    lv_anim_delete(t->icon_label, thumb_anim_cb);
    if (from == to) return;
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, t->icon_label);
    lv_anim_set_exec_cb(&a, thumb_anim_cb);
    lv_anim_set_values(&a, from, to);
    lv_anim_set_duration(&a, UI_GLASS_SLIDE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

void ui_panel_refresh_tile(int tile_id)
{
    if (tile_id < 0 || tile_id >= MAX_TILES) return;
    const ui_tile_t *t = &s_tiles[tile_id];
    if (!t->tile) return;   /* ui_panel_build() has not run yet */

    /* An unconfigured tile still toggles, so its ON state must show */
    const bool on = t->state, bars = s_layout == UI_LAYOUT_SLIDE;
    const bool shown = on || t->configured;

    if (s_pal->glass) {
        glass_refresh_tile(t, shown);
    } else {
        /* Daylight paints the whole card when ON; Slide fills the bar to the level */
        lv_obj_set_style_bg_color(t->tile,
            !shown ? s_pal->bg : on && !bars ? s_pal->accent : s_pal->card, LV_PART_MAIN);
        lv_obj_set_style_outline_width(t->tile, shown ? 0 : 2, LV_PART_MAIN);
        lv_obj_set_style_bg_color(t->icon_label,
            !on ? s_pal->puck : bars ? s_pal->bar_puck_on : s_pal->card_puck_on, LV_PART_MAIN);
        lv_obj_set_style_text_color(t->icon_label,
            !on ? s_pal->icon : bars ? s_pal->bar_icon_on : s_pal->card_icon_on, LV_PART_MAIN);
        lv_obj_set_style_text_color(t->name_label,
            !shown || (bars && !on) ? s_pal->muted : on && !bars ? s_pal->on_text : s_pal->text, LV_PART_MAIN);
        lv_obj_set_style_text_color(t->state_label,
            !on ? s_pal->muted : bars ? s_pal->text : s_pal->on_muted, LV_PART_MAIN);
    }

    if (t->fill) {
        int level = t->dimmable && t->level ? LV_MIN(t->level, 100) : 100;
        lv_obj_set_width(t->fill, UI_BAR_H + (UI_BAR_W - UI_BAR_H) * level / 100);
        lv_obj_set_flag(t->fill, LV_OBJ_FLAG_HIDDEN, !on);
    }

    lv_label_set_text(t->icon_label, t->icon ? t->icon : UI_ICON_POWER);
    lv_obj_set_flag(t->icon_label, LV_OBJ_FLAG_HIDDEN, !shown);
    lv_label_set_text(t->name_label, t->configured ? t->name : "Empty");
    if (!bars && !s_pal->glass) {   /* alone in its card, "Empty" goes in the middle */
        lv_obj_set_pos(t->name_label, shown ? UI_CARD_PAD : (UI_CARD_PAD + 2) / 2, shown ? 50 : 37);
        lv_obj_set_style_text_align(t->name_label,
            shown ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    }
    if (!t->configured)              lv_label_set_text(t->state_label, "");
    else if (!t->state)              lv_label_set_text(t->state_label, "Off");
    else if (t->dimmable && t->level) lv_label_set_text_fmt(t->state_label, "%u%%", t->level);
    else                             lv_label_set_text(t->state_label, "On");
}

static void build_all(void);

/* Also called from the settings' own events, so those go asynchronously */
static void rebuild(void)
{
    if (!s_home) return;
    bool settings = s_settings != NULL;
    ui_panel_hide_dimmer();
    settings_close();
    lv_anim_delete(s_loader_tiles, loader_anim_cb);
    lv_obj_delete(s_home);
    lv_obj_delete(s_conn_overlay);
    lv_obj_delete(s_dimmer_overlay);
    build_all();
    if (settings) ui_panel_show_settings();
}

void ui_panel_set_night_mode(bool night_on)
{
    if (night_on == s_night_mode) return;
    s_night_mode = night_on;
    rebuild();
}

void ui_panel_set_layout(uint8_t layout)
{
    if (layout >= UI_LAYOUT_COUNT || layout == s_layout) return;
    s_layout = layout;
    rebuild();
}

void ui_panel_show_dimmer(int tile_id, const char *name, uint8_t level)
{
    if (!s_dimmer_overlay) return;
    if (tile_id < 0 || tile_id >= MAX_TILES) return;

    s_dimmer_is_panel = false;
    s_dimmer_tile_id = tile_id;
    const char *icon = s_tiles[tile_id].icon;
    dimmer_open(name ? name : "Tile", icon ? icon : UI_ICON_POWER, LV_MIN(level, 100));
}

void ui_panel_hide_dimmer(void)
{
    if (!s_dimmer_overlay) return;
    lv_obj_add_flag(s_dimmer_overlay, LV_OBJ_FLAG_HIDDEN);
    s_dimmer_tile_id = -1;
    s_dimmer_is_panel = false;
    if (s_dimmer_idle_timer) {
        lv_timer_delete(s_dimmer_idle_timer);
        s_dimmer_idle_timer = NULL;
    }
}

void ui_panel_set_connection_overlay(bool connected, const char *status_text)
{
    if (!s_conn_overlay) return;

    s_connected = connected;
    if (connected) {
        lv_obj_add_flag(s_conn_overlay, LV_OBJ_FLAG_HIDDEN);
        /* A hidden loader keeps animating and stops LVGL from going idle */
        lv_anim_delete(s_loader_tiles, loader_anim_cb);
        return;
    }

    if (status_text) {
        lv_snprintf(s_conn_text, sizeof(s_conn_text), "%s", status_text);
        lv_label_set_text(s_conn_label, s_conn_text);
    }
    if (lv_obj_has_flag(s_conn_overlay, LV_OBJ_FLAG_HIDDEN)) {
        loader_start();
    }
    settings_close();
    lv_obj_remove_flag(s_conn_overlay, LV_OBJ_FLAG_HIDDEN);
}

/* ============================================================
   UI BUILD
   ============================================================ */

static void build_tile(int i)
{
    ui_tile_t *t = &s_tiles[i];
    const bool bars = s_layout == UI_LAYOUT_SLIDE;

    if (s_pal->glass) {
        t->tile = ui_theme_box(s_home, UI_EDGE_PX, HEADER_HEIGHT_PX + i * (UI_BAR_H + UI_BAR_GAP),
                               UI_BAR_W, UI_BAR_H, s_pal->groove, UI_BAR_H / 2);
        ui_theme_gradient(t->tile, s_pal->groove, s_pal->groove_end);
        /* Light on the lower rim makes it look cut into the panel */
        lv_obj_set_style_shadow_width(t->tile, 2, LV_PART_MAIN);
        lv_obj_set_style_shadow_offset_y(t->tile, 1, LV_PART_MAIN);
        lv_obj_set_style_shadow_color(t->tile, s_night_mode ? s_pal->line : s_pal->edge, LV_PART_MAIN);
        t->fill = NULL;
        t->name_label = ui_theme_label(t->tile, 0, 5, 86, &ui_font_14, s_pal->text,
                                       LV_TEXT_ALIGN_LEFT, "");
        t->state_label = ui_theme_label(t->tile, 0, 22, 86, &ui_font_12, s_pal->muted,
                                        LV_TEXT_ALIGN_LEFT, "");
        t->icon_label = ui_theme_puck(t->tile,
            t->state ? UI_BAR_W - UI_GLASS_PAD - UI_GLASS_THUMB_W : UI_GLASS_PAD,
            UI_GLASS_PAD, UI_GLASS_THUMB_H);
        lv_obj_set_width(t->icon_label, UI_GLASS_THUMB_W);
        ui_theme_raise(t->icon_label, s_pal, 6);
    } else if (bars) {
        t->tile = ui_theme_box(s_home, UI_EDGE_PX, HEADER_HEIGHT_PX + i * (UI_BAR_H + UI_BAR_GAP),
                               UI_BAR_W, UI_BAR_H, s_pal->card, UI_BAR_H / 2);
        t->fill = ui_theme_box(t->tile, 0, 0, UI_BAR_H, UI_BAR_H, s_pal->bar_fill, UI_BAR_H / 2);
        t->icon_label = ui_theme_puck(t->tile, (UI_BAR_H - UI_BAR_PUCK) / 2,
                                      (UI_BAR_H - UI_BAR_PUCK) / 2, UI_BAR_PUCK);
        t->name_label = ui_theme_label(t->tile, 45, 13, 70, &ui_font_14, s_pal->text,
                                       LV_TEXT_ALIGN_LEFT, "");
        t->state_label = ui_theme_label(t->tile, 114, 14, 36, &ui_font_12, s_pal->text,
                                        LV_TEXT_ALIGN_RIGHT, "");
    } else {
        t->tile = ui_theme_box(s_home, UI_EDGE_PX + (i & 1) * (UI_CARD_W + UI_CARD_GAP),
                               HEADER_HEIGHT_PX + 4 + (i / 2) * (UI_CARD_H + UI_CARD_GAP),
                               UI_CARD_W, UI_CARD_H, s_pal->card, UI_CARD_RADIUS);
        t->fill = NULL;
        t->icon_label = ui_theme_puck(t->tile, UI_CARD_PAD, UI_CARD_PAD, UI_CARD_PUCK);
        t->name_label = ui_theme_label(t->tile, UI_CARD_PAD, 50, UI_CARD_W - UI_CARD_PAD - 2,
                                       &ui_font_12, s_pal->text, LV_TEXT_ALIGN_LEFT, "");
        t->state_label = ui_theme_label(t->tile, UI_CARD_PAD, 65, UI_CARD_W - 2 * UI_CARD_PAD,
                                        &ui_font_12, s_pal->muted, LV_TEXT_ALIGN_LEFT, "");
    }
    /* Outlines, not borders: a border would push the content around.
     * Empty tiles have one inside their edge, a touched tile one outside. */
    lv_obj_set_style_outline_color(t->tile, s_pal->line, LV_PART_MAIN);
    lv_obj_set_style_outline_pad(t->tile, -2, LV_PART_MAIN);
    lv_obj_set_style_outline_width(t->tile, 2, LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_outline_color(t->tile, s_pal->glass ? s_pal->line : s_pal->accent,
                                   LV_PART_MAIN | LV_STATE_PRESSED);
    lv_obj_set_style_outline_pad(t->tile, 1, LV_PART_MAIN | LV_STATE_PRESSED);

    lv_obj_add_flag(t->tile, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(t->tile, tile_event_cb, LV_EVENT_ALL, t);
    ui_panel_refresh_tile(i);
}

/* Header and tiles, in the chosen layout */
static void build_home(void)
{
    s_home = build_screen();
    lv_obj_move_background(s_home);

    lv_obj_t *hdr = ui_theme_box(s_home, 0, 0, LCD_H_RES, HEADER_HEIGHT_PX, s_pal->bg, 0);
    lv_obj_add_flag(hdr, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(hdr, header_click_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_add_event_cb(hdr, header_hold_cb, LV_EVENT_LONG_PRESSED, NULL);
    ui_theme_label(hdr, 14, 9, 110, &ui_font_14, s_pal->text, LV_TEXT_ALIGN_LEFT, "Kommando");
    lv_obj_t *logo = ui_theme_create_mark(hdr, UI_LOGO_TILE, UI_LOGO_GAP, UI_LOGO_RADIUS,
                                          UI_LOGO_STROKE, s_pal, NULL);
    lv_obj_set_pos(logo, 141, 9);

    for (int i = 0; i < MAX_TILES; i++) build_tile(i);
}

static void build_connection_overlay(void)
{
    /* Opaque: LVGL then skips the tiles below while the loader animates */
    s_conn_overlay = build_screen();
    lv_obj_add_flag(s_conn_overlay, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *loader = ui_theme_create_mark(s_conn_overlay, UI_LOADER_TILE, UI_LOADER_GAP,
                                            UI_LOADER_RADIUS, UI_LOADER_STROKE, s_pal, s_loader_tiles);
    lv_obj_align(loader, LV_ALIGN_TOP_MID, 0, 92);

    ui_theme_label(s_conn_overlay, 0, 196, LCD_H_RES, &ui_font_18, s_pal->text,
                   LV_TEXT_ALIGN_CENTER, "Styr Lab");
    s_conn_label = ui_theme_label(s_conn_overlay, 12, 224, LCD_H_RES - 24, &ui_font_14, s_pal->muted,
                                  LV_TEXT_ALIGN_CENTER, s_conn_text);
    lv_label_set_long_mode(s_conn_label, LV_LABEL_LONG_WRAP);
    lv_obj_set_height(s_conn_label, LV_SIZE_CONTENT);

    if (s_connected) lv_obj_add_flag(s_conn_overlay, LV_OBJ_FLAG_HIDDEN);
    else             loader_start();
}

static void build_dial(void)
{
    s_dimmer_slider = lv_arc_create(s_dimmer_overlay);
    lv_obj_remove_style_all(s_dimmer_slider);
    lv_obj_set_size(s_dimmer_slider, UI_DIAL_SIZE, UI_DIAL_SIZE);
    lv_obj_align(s_dimmer_slider, LV_ALIGN_TOP_MID, 0, 62);
    lv_obj_set_style_pad_all(s_dimmer_slider, UI_DIAL_ARC_PAD, LV_PART_MAIN);
    lv_arc_set_bg_angles(s_dimmer_slider, 135, 45);
    lv_arc_set_range(s_dimmer_slider, 0, 100);
    const lv_part_t parts[] = { LV_PART_MAIN, LV_PART_INDICATOR };
    for (int i = 0; i < 2; i++) {
        lv_obj_set_style_arc_width(s_dimmer_slider, UI_DIAL_ARC_W, parts[i]);
        lv_obj_set_style_arc_rounded(s_dimmer_slider, true, parts[i]);
        lv_obj_set_style_arc_color(s_dimmer_slider, i ? s_pal->accent : s_pal->groove, parts[i]);
        lv_obj_set_style_arc_opa(s_dimmer_slider, LV_OPA_COVER, parts[i]);
    }
    lv_obj_add_event_cb(s_dimmer_slider, dial_draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(s_dimmer_slider, dimmer_slider_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    lv_obj_t *knob = ui_theme_box(s_dimmer_slider, 0, 0, UI_DIAL_KNOB, UI_DIAL_KNOB,
                                  s_pal->shine, LV_RADIUS_CIRCLE);
    ui_theme_raise(knob, s_pal, 9);
    lv_obj_center(knob);
    lv_obj_t *face = ui_theme_box(knob, 0, 0, UI_DIAL_FACE, UI_DIAL_FACE, s_pal->shine_end, LV_RADIUS_CIRCLE);
    ui_theme_gradient(face, s_pal->shine_end, s_pal->shine);
    lv_obj_center(face);
    s_dimmer_grip = ui_theme_box(knob, 0, 0, UI_DIAL_DOT, UI_DIAL_DOT, s_pal->accent, LV_RADIUS_CIRCLE);
    s_dimmer_value = ui_theme_label(face, 0, (UI_DIAL_FACE - lv_font_get_line_height(&ui_font_36)) / 2,
                                    UI_DIAL_FACE, &ui_font_36, s_pal->text, LV_TEXT_ALIGN_CENTER, "");
    s_dimmer_icon = NULL;
    build_done_button(s_dimmer_overlay, dimmer_overlay_click_cb);
}

static void build_dimmer(void)
{
    s_dimmer_overlay = build_screen();
    lv_obj_add_flag(s_dimmer_overlay, LV_OBJ_FLAG_HIDDEN | LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(s_dimmer_overlay, dimmer_overlay_click_cb, LV_EVENT_CLICKED, NULL);

    s_dimmer_title = ui_theme_label(s_dimmer_overlay, 12, 14, LCD_H_RES - 24, &ui_font_14, s_pal->muted,
                                    LV_TEXT_ALIGN_CENTER, "");
    if (s_pal->glass) {
        lv_obj_set_y(s_dimmer_title, 24);
        lv_obj_set_style_text_color(s_dimmer_title, s_pal->text, LV_PART_MAIN);
        build_dial();
        return;
    }
    s_dimmer_value = ui_theme_label(s_dimmer_overlay, 0, 34, LCD_H_RES, &ui_font_36, s_pal->text,
                                    LV_TEXT_ALIGN_CENTER, "");

    s_dimmer_slider = lv_slider_create(s_dimmer_overlay);
    lv_obj_remove_style_all(s_dimmer_slider);
    lv_obj_set_size(s_dimmer_slider, UI_SLIDER_W, UI_SLIDER_H);
    lv_obj_align(s_dimmer_slider, LV_ALIGN_BOTTOM_MID, 0, -14);
    lv_slider_set_range(s_dimmer_slider, UI_SLIDER_MIN_VALUE, 100);
    lv_obj_set_style_bg_color(s_dimmer_slider, s_pal->card, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_dimmer_slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(s_dimmer_slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(s_dimmer_slider, UI_SLIDER_RADIUS, LV_PART_MAIN);
    lv_obj_set_style_radius(s_dimmer_slider, UI_SLIDER_RADIUS, LV_PART_INDICATOR);
    lv_obj_add_event_cb(s_dimmer_slider, dimmer_slider_event_cb, LV_EVENT_VALUE_CHANGED, NULL);

    s_dimmer_grip = ui_theme_box(s_dimmer_slider, (UI_SLIDER_W - 28) / 2, 0, 28, 4, s_pal->on_text, 2);
    s_dimmer_icon = ui_theme_label(s_dimmer_slider, 0, UI_SLIDER_H - 40, UI_SLIDER_W, &ui_font_icons,
                                   s_pal->on_text, LV_TEXT_ALIGN_CENTER, "");
}

static void build_all(void)
{
    s_pal = ui_theme_palette(s_layout == UI_LAYOUT_GLASS, s_night_mode);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, s_pal->bg, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);
    build_home();
    build_connection_overlay();
    build_dimmer();
}

void ui_panel_build(lv_display_t *disp)
{
    (void)disp;   /* Reserved for multi-display use */

    lv_obj_t *scr = lv_screen_active();
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    /* Any touch resets the inactivity timer */
    lv_obj_add_event_cb(scr, global_touch_cb, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(scr, swipe_cb, LV_EVENT_GESTURE, NULL);

    for (int i = 0; i < MAX_TILES; i++) {
        s_tiles[i].id         = i;
        s_tiles[i].state      = false;
        s_tiles[i].configured = false;
        snprintf(s_tiles[i].name, TILE_NAME_MAX_LEN, "Tile_%d", i);
    }
    build_all();

    UI_LOGI(TAG, "Panel UI ready — %d tiles, %s layout", MAX_TILES, LAYOUT_NAME[s_layout]);
}
