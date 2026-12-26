/*
 * Headless tests for the real UI module (main/ui) running on real LVGL.
 *
 * No SDL and no hardware: time comes from a fake tick, touches from a fake
 * pointer, and the flush callback discards the pixels. Run with `make ui`.
 */
#include "ui_panel.h"
#include "ui_state.h"
#include "ui_config.h"
#include "ui_events.h"
#include "lvgl.h"

#include <stdio.h>
#include <string.h>

static int g_failures = 0;
static int g_total    = 0;

#define EXPECT(cond, msg) do { \
    g_total++; \
    if (!(cond)) { \
        g_failures++; \
        fprintf(stderr, "FAIL %s:%d  %s\n", __FILE__, __LINE__, msg); \
    } \
} while (0)

/* ---------- Fake platform ---------- */

static bool s_active, s_hw_sleeping;
static int  s_taps, s_last_tap_id, s_holds, s_last_hold_level;
static int  s_dims, s_last_dim_id, s_last_dim_level;
static int  s_applies, s_reports, s_last_report;
static bool s_last_tap_state;
static int  s_layouts, s_last_layout;

static bool cb_active(void)   { return s_active; }
static bool cb_sleeping(void) { return s_hw_sleeping; }
static void cb_touch(void)    { s_active = true; }   /* like screen_wake() */
static void cb_tap(int id, bool on)       { s_taps++; s_last_tap_id = id; s_last_tap_state = on; }
static void cb_hold(int id, uint8_t lvl)  { (void)id; s_holds++; s_last_hold_level = lvl; }
static void cb_dim(int id, uint8_t lvl)   { s_dims++; s_last_dim_id = id; s_last_dim_level = lvl; }
static int  cb_get_bl(void)               { return 60; }
static void cb_bl_apply(uint8_t pct)      { (void)pct; s_applies++; }
static void cb_bl_report(uint8_t pct)     { s_reports++; s_last_report = pct; }

static void cb_layout(uint8_t layout)     { s_layouts++; s_last_layout = layout; }

static const ui_platform_cbs_t s_cbs = {
    .is_screen_active      = cb_active,
    .is_screen_hw_sleeping = cb_sleeping,
    .on_screen_touch       = cb_touch,
    .on_tile_tap           = cb_tap,
    .on_tile_hold          = cb_hold,
    .on_dim_change         = cb_dim,
    .get_backlight_pct     = cb_get_bl,
    .on_brightness_apply   = cb_bl_apply,
    .on_brightness_report  = cb_bl_report,
    .on_layout_change      = cb_layout,
};

/* ---------- Fake time, display and pointer ---------- */

static uint32_t   s_now;
static bool       s_pressed;
static lv_point_t s_point;
static uint8_t    s_buf[LCD_H_RES * 40 * 2];

static uint32_t tick_cb(void) { return s_now; }
static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)a; (void)px;
    lv_display_flush_ready(d);
}
static void read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = s_point;
    data->state = s_pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void run_ms(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        s_now += 5;
        lv_timer_handler();
    }
}

static void press_at(int x, int y, uint32_t ms)
{
    s_point.x = x;
    s_point.y = y;
    s_pressed = true;
    run_ms(ms);
    s_pressed = false;
    run_ms(100);
}

static void swipe(int x0, int y0, int x1, int y1, uint32_t ms)
{
    s_pressed = true;
    for (uint32_t t = 0; t <= ms; t += 5) {
        s_point.x = x0 + (x1 - x0) * (int)t / (int)ms;
        s_point.y = y0 + (y1 - y0) * (int)t / (int)ms;
        run_ms(5);
    }
    s_pressed = false;
    run_ms(100);
}

/* Like swipe(), but rests at the end until the last position has been read */
static void drag(int x0, int y0, int x1, int y1, uint32_t ms)
{
    s_pressed = true;
    for (uint32_t t = 0; t <= ms + 100; t += 5) {
        int done = (int)LV_MIN(t, ms);
        s_point.x = x0 + (x1 - x0) * done / (int)ms;
        s_point.y = y0 + (y1 - y0) * done / (int)ms;
        run_ms(5);
    }
    s_pressed = false;
    run_ms(100);
}

static void press_tile(int id, uint32_t ms)
{
    lv_area_t a;
    lv_obj_get_coords(s_tiles[id].tile, &a);
    press_at((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2, ms);
}

/* ---------- Widget lookup (the handles are private to ui_panel.c) ---------- */

static lv_obj_t *find_class(lv_obj_t *root, const lv_obj_class_t *cls)
{
    if (lv_obj_check_type(root, cls)) return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); i++) {
        lv_obj_t *hit = find_class(lv_obj_get_child(root, (int32_t)i), cls);
        if (hit) return hit;
    }
    return NULL;
}

static lv_obj_t *find_text(lv_obj_t *root, const char *text)
{
    if (lv_obj_check_type(root, &lv_label_class) &&
        strcmp(lv_label_get_text(root), text) == 0) return root;
    for (uint32_t i = 0; i < lv_obj_get_child_count(root); i++) {
        lv_obj_t *hit = find_text(lv_obj_get_child(root, (int32_t)i), text);
        if (hit) return hit;
    }
    return NULL;
}

/* The Glass layout dims with a dial, the others with a slider */
static lv_obj_t *slider(void)
{
    lv_obj_t *arc = find_class(lv_screen_active(), &lv_arc_class);
    return arc ? arc : find_class(lv_screen_active(), &lv_slider_class);
}
static bool has_dial(void)         { return lv_obj_check_type(slider(), &lv_arc_class); }
static int  dim_value(void)
{
    return has_dial() ? lv_arc_get_value(slider()) : lv_slider_get_value(slider());
}
static void set_dim_value(int v)
{
    if (has_dial()) lv_arc_set_value(slider(), v);
    else            lv_slider_set_value(slider(), v, LV_ANIM_OFF);
    lv_obj_send_event(slider(), LV_EVENT_VALUE_CHANGED, NULL);
}
static bool dimmer_open(void)      { return lv_obj_is_visible(slider()); }
static bool connecting_shown(void)
{
    return lv_obj_is_visible(find_text(lv_screen_active(), "Styr Lab"));
}
static bool settings_open(void)
{
    lv_obj_t *title = find_text(lv_screen_active(), "Settings");
    return title && lv_obj_is_visible(title);
}
static void press_text(const char *text)
{
    lv_area_t a;
    lv_obj_get_coords(find_text(lv_screen_active(), text), &a);
    press_at((a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2, 60);
}

static int layout_shown(void)
{
    return has_dial() ? UI_LAYOUT_GLASS : s_tiles[0].fill ? UI_LAYOUT_SLIDE : UI_LAYOUT_DAYLIGHT;
}

/* Each layout shows ON in its own way */
static bool painted(int id, bool on, bool night)
{
    const ui_palette_t *p = ui_theme_palette(has_dial(), night);
    if (has_dial()) {
        return lv_color_eq(lv_obj_get_style_text_color(s_tiles[id].icon_label, LV_PART_MAIN),
                           on ? p->accent : p->icon);
    }
    if (s_tiles[id].fill) {
        return lv_obj_has_flag(s_tiles[id].fill, LV_OBJ_FLAG_HIDDEN) == !on &&
               lv_color_eq(lv_obj_get_style_bg_color(s_tiles[id].fill, LV_PART_MAIN), p->bar_fill);
    }
    return lv_color_eq(lv_obj_get_style_bg_color(s_tiles[id].tile, LV_PART_MAIN),
                       on ? p->accent : p->card);
}

/* Tile 0 dimmable at 40 %, tile 1 plain, both off, screen on, no overlay. */
static void reset(void)
{
    ui_panel_hide_dimmer();
    ui_panel_set_night_mode(false);
    ui_panel_set_connection_overlay(true, NULL);
    for (int i = 0; i < MAX_TILES; i++) {
        ui_panel_apply_tile(i, true, "Tile", i == 0, false, i == 0 ? 40 : 0);
        s_tiles[i].suppress_next_click = false;
    }
    s_active = true;
    s_hw_sleeping = false;
    run_ms(200);
    s_taps = s_holds = s_dims = s_applies = s_reports = s_layouts = 0;
}

/* ---------- Tests ---------- */

static void test_connection_overlay(void)
{
    EXPECT(connecting_shown(), "overlay is shown right after the build");
    press_tile(1, 60);
    EXPECT(s_taps == 0, "overlay blocks tile taps");
    ui_panel_set_connection_overlay(true, NULL);
    EXPECT(!connecting_shown(), "overlay hides once connected");
    ui_panel_set_connection_overlay(false, "Lost");
    EXPECT(connecting_shown(), "overlay comes back on disconnect");
    EXPECT(lv_anim_count_running() > 0, "loader runs again on disconnect");
}

/* zigbee.c skips hiding the overlay while ui_panel_is_connected() is true, so
 * that must never hold while the overlay shows, also after a rebuild. */
static void test_is_connected_matches_overlay(void)
{
    for (int connected = 0; connected <= 1; connected++) {
        ui_panel_set_connection_overlay(connected, "Waking up...");
        for (int layout = 0; layout < UI_LAYOUT_COUNT; layout++) {
            ui_panel_set_layout((uint8_t)layout);
            run_ms(50);
            EXPECT(ui_panel_is_connected() == connected, "a new layout keeps the connection state");
            EXPECT(connecting_shown() == !connected, "a new layout keeps the overlay as it was");
        }
        ui_panel_set_night_mode(true);
        run_ms(50);
        EXPECT(ui_panel_is_connected() == connected && connecting_shown() == !connected,
               "night mode keeps both too");
        ui_panel_set_night_mode(false);
    }
}

/* A touch on the background, outside any tile or button */
static void test_background_touch_wakes(void)
{
    reset();
    s_active = false;
    s_pressed = true;
    s_point.x = LCD_H_RES / 2;
    s_point.y = LCD_V_RES - 1;
    run_ms(60);
    EXPECT(s_active, "the press itself wakes the screen");
    s_active = false;
    run_ms(60);
    EXPECT(s_active, "a finger that stays down keeps it awake");
    s_active = false;
    s_pressed = false;
    run_ms(100);
    EXPECT(s_active, "so does the release");
    EXPECT(s_taps == 0, "and no tile toggles");
}

/* With nothing to draw, LVGL must have no timer due: the LVGL task then sleeps. */
static void test_idle_when_nothing_happens(void)
{
    reset();
    run_ms(1000);
    EXPECT(lv_anim_count_running() == 0, "hidden loader does not keep animating");

    press_tile(0, TILE_LONG_PRESS_MS + 200);
    EXPECT(dimmer_open(), "dimmer opens");
    run_ms(DIMMER_IDLE_TIMEOUT_MS + 1000);
    EXPECT(!dimmer_open(), "dimmer closes by itself");

    /* The device reads touch on interrupt, so ignore the polling timer here */
    lv_timer_t *read_timer = lv_indev_get_read_timer(lv_indev_get_next(NULL));
    lv_timer_pause(read_timer);
    run_ms(200);
    EXPECT(lv_timer_handler() == LV_NO_TIMER_READY, "no timer left running");
    lv_timer_resume(read_timer);
}

static void test_layout(void)
{
    reset();
    for (int i = 0; i < MAX_TILES; i++) {
        lv_area_t a;
        lv_obj_get_coords(s_tiles[i].tile, &a);
        EXPECT(a.y1 >= HEADER_HEIGHT_PX, "tile does not cover the header");
        EXPECT(a.x1 >= 0 && a.x2 < LCD_H_RES && a.y2 < LCD_V_RES, "tile is on screen");
    }
}

static void test_tap(void)
{
    reset();
    for (int i = 0; i < MAX_TILES; i++) {
        press_tile(i, 60);
        EXPECT(s_taps == i + 1 && s_last_tap_id == i && s_last_tap_state, "tap reports ON");
        EXPECT(painted(i, true, false), "tapped tile is painted ON");
    }
    press_tile(2, 60);
    EXPECT(s_last_tap_id == 2 && !s_last_tap_state, "second tap reports OFF");
    EXPECT(painted(2, false, false), "tile is painted OFF again");
}

static void test_long_press_opens_dimmer(void)
{
    reset();
    press_tile(0, TILE_LONG_PRESS_MS + 100);
    EXPECT(dimmer_open(), "long press opens the dimmer");
    EXPECT(s_holds == 1 && s_last_hold_level == 40, "hold is reported with the level");
    EXPECT(s_taps == 0 && !s_tiles[0].state, "releasing a long press does not toggle");
    EXPECT(dim_value() == 40, "slider starts at the tile level");

    ui_panel_hide_dimmer();
    press_tile(0, 60);
    EXPECT(s_taps == 1, "the next short tap toggles normally");
}

static void test_long_press_ignored_when_not_dimmable(void)
{
    reset();
    press_tile(1, TILE_LONG_PRESS_MS + 100);
    EXPECT(!dimmer_open() && s_holds == 0, "no dimmer on a plain tile");
    EXPECT(s_taps == 1, "a slow press on a plain tile still toggles it");
}

static void test_wake_tap_toggles(void)
{
    reset();
    s_active = false;
    press_tile(1, 60);
    EXPECT(s_active && s_taps == 1, "short press on a dimmed screen wakes and toggles");

    s_active = false;
    press_tile(1, TILE_LONG_PRESS_MS + 100);
    EXPECT(s_active && s_taps == 2, "slow press on a dimmed screen wakes and toggles");

    s_active = false;
    press_tile(0, TILE_LONG_PRESS_MS + 100);
    EXPECT(s_active && dimmer_open() && s_taps == 2, "long press on a dimmed screen opens the dimmer");

    reset();
    s_active = false;
    s_hw_sleeping = true;
    press_tile(1, 60);
    EXPECT(s_taps == 1, "a tap on a sleeping screen wakes and toggles");
}

static void test_dimmer_slider_and_idle_close(void)
{
    reset();
    press_tile(0, TILE_LONG_PRESS_MS + 100);
    set_dim_value(75);
    EXPECT(s_dims == 1 && s_last_dim_id == 0 && s_last_dim_level == 75, "slider reports the tile level");
    EXPECT(s_applies == 0, "tile dimmer leaves the panel brightness alone");
    run_ms(DIMMER_IDLE_TIMEOUT_MS - 1000);
    EXPECT(dimmer_open(), "dimmer stays open before the idle timeout");
    run_ms(2000);
    EXPECT(!dimmer_open(), "dimmer closes when idle");
}

static void test_header_brightness(void)
{
    reset();
    press_at(LCD_H_RES / 2, HEADER_HEIGHT_PX / 2, 60);
    EXPECT(s_taps == 0, "header tap does not hit a tile");
    EXPECT(dimmer_open(), "header tap opens the brightness slider");
    EXPECT(dim_value() == 60, "slider starts at the panel brightness");

    for (int v = 61; v <= 65; v++) {
        set_dim_value(v);
        run_ms(20);
    }
    EXPECT(s_applies == 5 && s_reports == 0, "brightness applies at once, report waits");
    run_ms(300);
    EXPECT(s_reports == 1 && s_last_report == 65, "only the final brightness is reported");
    EXPECT(s_dims == 0, "panel brightness is not sent as a tile level");

    reset();
    s_active = false;
    press_at(LCD_H_RES / 2, HEADER_HEIGHT_PX / 2, 60);
    EXPECT(s_active && !dimmer_open(), "header tap on a dimmed screen only wakes");
}

static void test_dimmer_drag(void)
{
    reset();
    ui_panel_show_dimmer(0, "Tile", 40);
    run_ms(50);
    lv_area_t a;
    lv_obj_get_coords(slider(), &a);
    int x = (a.x1 + a.x2) / 2;
    if (has_dial()) {
        int y = (a.y1 + a.y2) / 2;
        drag(x - 60, y, x, y - 60, 400);
        EXPECT(LV_ABS(s_last_dim_level - 50) <= 1, "dragging to the top of the dial gives 50 %");
        drag(x, y - 60, x + 60, y, 400);
        EXPECT(LV_ABS(s_last_dim_level - 83) <= 1, "dragging on to the right gives 83 %");
        drag(x + 60, y, x + 45, y + 60, 400);
        EXPECT(s_last_dim_level == 100, "past the end stops at 100 %");
        EXPECT(dimmer_open() && !settings_open(), "dragging the dial is not a swipe");
        press_text("Done");
        EXPECT(!dimmer_open() && s_taps == 0, "Done closes the dial");
        return;
    }
    swipe(x, a.y1 + 60, x, a.y1 - 8, 150);
    EXPECT(s_last_dim_level == 100, "dragging to the top gives 100 %");
    EXPECT(dimmer_open() && !settings_open(), "dragging up in the dimmer is not a swipe");
    swipe(x, a.y1 + 20, x, a.y2, 150);
    EXPECT(s_last_dim_level == 0 && lv_slider_get_value(slider()) == 0, "dragging to the bottom stops at 0 %");
    ui_panel_hide_dimmer();
}

static void test_settings_open_and_close(void)
{
    reset();
    press_at(LCD_H_RES - 20, HEADER_HEIGHT_PX / 2, TILE_LONG_PRESS_MS + 100);
    EXPECT(settings_open(), "holding the header opens the settings");
    EXPECT(!dimmer_open(), "holding the header does not open the brightness");
    press_text("Done");
    EXPECT(!settings_open(), "Done closes the settings");

    swipe(60, LCD_V_RES - 10, 60, LCD_V_RES - 130, 150);
    EXPECT(settings_open(), "swiping up from the bottom opens the settings");
    EXPECT(s_taps == 0 && s_holds == 0, "the swipe does not touch the tile under it");
    swipe(60, 100, 60, 230, 150);
    EXPECT(!settings_open(), "swiping down closes them");
    EXPECT(s_layouts == 0, "none of this picked a layout");

    swipe(60, 160, 60, 50, 150);
    EXPECT(!settings_open(), "a swipe from the middle is ignored");
    swipe(60, LCD_V_RES - 10, 60, LCD_V_RES - 50, TILE_LONG_PRESS_MS + 100);
    EXPECT(s_holds == 0 && !dimmer_open(), "a slow drag is not a hold");

    reset();
    s_active = false;
    swipe(60, LCD_V_RES - 10, 60, LCD_V_RES - 130, 150);
    EXPECT(s_active && !settings_open() && s_taps == 0, "a swipe on a dimmed screen only wakes");

    reset();
    ui_panel_show_settings();
    run_ms(SETTINGS_IDLE_TIMEOUT_MS + 500);
    EXPECT(!settings_open(), "settings close when idle");
    ui_panel_show_settings();
    ui_panel_set_connection_overlay(false, NULL);
    run_ms(50);
    EXPECT(!settings_open() && connecting_shown(), "losing the network closes the settings");
}

static void test_switch_layout(void)
{
    static const char *const name[UI_LAYOUT_COUNT] = { "Daylight", "Slide", "Glass" };
    reset();
    ui_panel_apply_tile(0, true, "Ceiling", true, true, 50);
    s_tiles[0].icon = UI_ICON_LAMP;
    ui_panel_refresh_tile(0);
    int first = layout_shown();

    ui_panel_show_settings();
    run_ms(50);
    for (int i = 1; i <= UI_LAYOUT_COUNT; i++) {   /* the last step returns to the first */
        int next = (first + i) % UI_LAYOUT_COUNT;
        press_text(name[next]);
        EXPECT(s_layouts == i && s_last_layout == next, "the choice is reported once");
        EXPECT(layout_shown() == next, "the panel is rebuilt in the chosen layout");
        EXPECT(settings_open(), "the settings stay open");
        EXPECT(painted(0, true, false), "the tile is still ON");
        EXPECT(strcmp(lv_label_get_text(s_tiles[0].name_label), "Ceiling") == 0, "the name survives");
        EXPECT(strcmp(lv_label_get_text(s_tiles[0].icon_label), UI_ICON_LAMP) == 0, "the icon survives");
        EXPECT(strcmp(lv_label_get_text(s_tiles[0].state_label), "50%") == 0, "the level survives");
        press_text(name[next]);
        EXPECT(s_layouts == i, "picking the current layout does nothing");
    }

    ui_panel_set_night_mode(true);
    run_ms(50);
    EXPECT(settings_open(), "night mode keeps the settings open");
    ui_panel_set_night_mode(false);
    run_ms(50);
    press_text("Done");
    EXPECT(!settings_open(), "Done still closes them");
    ui_panel_set_layout(UI_LAYOUT_COUNT);
    EXPECT(layout_shown() == first, "an unknown stored layout is ignored");
}

/* The glass button slides over and then rests, so that LVGL can go idle */
static void test_glass_button(void)
{
    reset();
    if (!has_dial()) return;
    int off = lv_obj_get_x(s_tiles[1].icon_label);
    press_tile(1, 60);
    run_ms(UI_GLASS_SLIDE_MS + 100);
    lv_area_t button, name;
    lv_obj_get_coords(s_tiles[1].icon_label, &button);
    lv_obj_get_coords(s_tiles[1].name_label, &name);
    EXPECT(lv_obj_get_x(s_tiles[1].icon_label) > off + 50, "ON moves the button to the right");
    EXPECT(name.x2 < button.x1, "the name does not run under the button");
    EXPECT(lv_anim_count_running() == 0, "the slide ends");
    press_tile(1, 60);
    run_ms(UI_GLASS_SLIDE_MS + 100);
    lv_obj_get_coords(s_tiles[1].icon_label, &button);
    lv_obj_get_coords(s_tiles[1].name_label, &name);
    EXPECT(lv_obj_get_x(s_tiles[1].icon_label) == off, "OFF moves it back");
    EXPECT(name.x1 > button.x2, "the name is on the free side again");
}

/* The fill must reach the level but never get shorter than the round icon */
static void test_slide_fill(void)
{
    reset();
    if (!s_tiles[0].fill) return;
    ui_panel_apply_tile(0, true, "Tile", true, true, 100);
    run_ms(50);
    EXPECT(lv_obj_get_width(s_tiles[0].fill) == UI_BAR_W, "100 % fills the bar");
    ui_panel_apply_tile(0, true, "Tile", true, true, 1);
    run_ms(50);
    EXPECT(lv_obj_get_width(s_tiles[0].fill) >= UI_BAR_H, "1 % still covers the icon");
}

/* Rebuilding must give back everything it used: the device has a 64 KB heap */
static void test_no_leak(void)
{
    reset();
    lv_mem_monitor_t before, after;
    ui_panel_set_night_mode(true);
    ui_panel_set_night_mode(false);
    ui_panel_set_layout(UI_LAYOUT_GLASS);
    run_ms(200);
    lv_mem_monitor(&before);
    for (int i = 0; i < 24; i++) {
        ui_panel_set_layout((uint8_t)(i % UI_LAYOUT_COUNT));
        ui_panel_set_night_mode(!(i & 1));
        ui_panel_show_settings();
        run_ms(100);
        press_text("Done");
    }
    run_ms(200);
    lv_mem_monitor(&after);
    printf("   LVGL heap: %u bytes used, %u at most (64-bit build)\n",
           (unsigned)(after.total_size - after.free_size), (unsigned)after.max_used);
    EXPECT(after.free_size + 512 >= before.free_size, "switching layouts does not leak");
}

static void test_night_mode(void)
{
    reset();
    ui_panel_apply_tile(1, true, "Lamp", false, true, 0);
    ui_panel_set_night_mode(true);
    EXPECT(painted(1, true, true), "ON tile is repainted for night");
    EXPECT(painted(2, false, true), "OFF tile is repainted too");
    ui_panel_set_night_mode(false);
    EXPECT(painted(1, true, false), "day colour comes back");
}

static void test_state_line(void)
{
    reset();
    EXPECT(strcmp(lv_label_get_text(s_tiles[1].state_label), "Off") == 0, "OFF tile reads Off");
    press_tile(1, 60);
    EXPECT(strcmp(lv_label_get_text(s_tiles[1].state_label), "On") == 0, "ON tile reads On");
    press_tile(0, 60);
    EXPECT(strcmp(lv_label_get_text(s_tiles[0].state_label), "40%") == 0, "dimmable tile reads its level");
}

static void test_apply_tile_limits(void)
{
    reset();
    ui_panel_apply_tile(-1, true, "x", true, true, 1);
    ui_panel_apply_tile(MAX_TILES, true, "x", true, true, 1);
    ui_panel_show_dimmer(MAX_TILES, "x", 1);
    EXPECT(!dimmer_open(), "out-of-range tile ids are ignored");

    char big[TILE_NAME_MAX_LEN * 2];
    memset(big, 'A', sizeof(big) - 1);
    big[sizeof(big) - 1] = '\0';
    ui_panel_apply_tile(3, true, big, false, false, 0);
    EXPECT(strlen(s_tiles[3].name) == TILE_NAME_MAX_LEN - 1, "long name is truncated");

    ui_panel_apply_tile(3, false, NULL, false, false, 0);
    EXPECT(strcmp(lv_label_get_text(s_tiles[3].name_label), "Empty") == 0, "unconfigured tile reads Empty");
}

int main(void)
{
    lv_init();
    lv_tick_set_cb(tick_cb);
    lv_display_t *disp = lv_display_create(LCD_H_RES, LCD_V_RES);
    lv_display_set_flush_cb(disp, flush_cb);
    lv_display_set_buffers(disp, s_buf, NULL, sizeof(s_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_indev_t *indev = lv_indev_create();
    lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(indev, read_cb);

    s_active = true;
    ui_panel_init(&s_cbs);
    ui_panel_set_connection_overlay(true, NULL);
    EXPECT(!ui_panel_is_connected(), "a call before the build is not remembered");
    ui_panel_build(disp);
    run_ms(100);

    test_connection_overlay();
    test_is_connected_matches_overlay();
    for (int layout = 0; layout < UI_LAYOUT_COUNT; layout++) {
        printf("-- layout %d\n", layout);
        ui_panel_set_layout((uint8_t)layout);
        test_idle_when_nothing_happens();
        test_layout();
        test_tap();
        test_background_touch_wakes();
        test_long_press_opens_dimmer();
        test_long_press_ignored_when_not_dimmable();
        test_wake_tap_toggles();
        test_dimmer_slider_and_idle_close();
        test_dimmer_drag();
        test_header_brightness();
        test_night_mode();
        test_state_line();
        test_apply_tile_limits();
        test_settings_open_and_close();
        test_switch_layout();
        test_slide_fill();
        test_glass_button();
    }
    test_no_leak();

    printf("%d/%d assertions passed\n", g_total - g_failures, g_total);
    return g_failures == 0 ? 0 : 1;
}
