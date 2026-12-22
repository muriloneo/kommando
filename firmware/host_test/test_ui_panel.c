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

static bool cb_active(void)   { return s_active; }
static bool cb_sleeping(void) { return s_hw_sleeping; }
static void cb_touch(void)    { s_active = true; }   /* like screen_wake() */
static void cb_tap(int id, bool on)       { s_taps++; s_last_tap_id = id; s_last_tap_state = on; }
static void cb_hold(int id, uint8_t lvl)  { (void)id; s_holds++; s_last_hold_level = lvl; }
static void cb_dim(int id, uint8_t lvl)   { s_dims++; s_last_dim_id = id; s_last_dim_level = lvl; }
static int  cb_get_bl(void)               { return 60; }
static void cb_bl_apply(uint8_t pct)      { (void)pct; s_applies++; }
static void cb_bl_report(uint8_t pct)     { s_reports++; s_last_report = pct; }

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

static lv_obj_t *slider(void)      { return find_class(lv_screen_active(), &lv_slider_class); }
static bool dimmer_open(void)      { return lv_obj_is_visible(slider()); }
static bool connecting_shown(void)
{
    return lv_obj_is_visible(find_class(lv_screen_active(), &lv_spinner_class));
}
static bool bg_is(int id, lv_color_t c)
{
    return lv_color_eq(lv_obj_get_style_bg_color(s_tiles[id].tile, LV_PART_MAIN), c);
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
    s_taps = s_holds = s_dims = s_applies = s_reports = 0;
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
    EXPECT(lv_anim_count_running() > 0, "spinner turns again on disconnect");
}

/* With nothing to draw, LVGL must have no timer due: the LVGL task then sleeps. */
static void test_idle_when_nothing_happens(void)
{
    reset();
    run_ms(1000);
    EXPECT(lv_anim_count_running() == 0, "hidden spinner does not keep animating");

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
        EXPECT(bg_is(i, lv_color_make(COLOR_TILE_ON)), "tapped tile is painted ON");
    }
    press_tile(2, 60);
    EXPECT(s_last_tap_id == 2 && !s_last_tap_state, "second tap reports OFF");
    EXPECT(bg_is(2, lv_color_make(COLOR_TILE_OFF)), "tile is painted OFF again");
}

static void test_long_press_opens_dimmer(void)
{
    reset();
    press_tile(0, TILE_LONG_PRESS_MS + 100);
    EXPECT(dimmer_open(), "long press opens the dimmer");
    EXPECT(s_holds == 1 && s_last_hold_level == 40, "hold is reported with the level");
    EXPECT(s_taps == 0 && !s_tiles[0].state, "releasing a long press does not toggle");
    EXPECT(lv_slider_get_value(slider()) == 40, "slider starts at the tile level");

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

static void test_wake_does_not_toggle(void)
{
    reset();
    s_active = false;
    press_tile(1, 60);
    EXPECT(s_active && s_taps == 0, "short press on a dimmed screen only wakes");

    s_active = false;
    press_tile(1, TILE_LONG_PRESS_MS + 100);
    EXPECT(s_active && s_taps == 0, "slow press on a dimmed screen only wakes");
    press_tile(1, 60);
    EXPECT(s_taps == 1, "the tap after waking toggles");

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
    lv_slider_set_value(slider(), 75, LV_ANIM_OFF);
    lv_obj_send_event(slider(), LV_EVENT_VALUE_CHANGED, NULL);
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
    EXPECT(lv_slider_get_value(slider()) == 60, "slider starts at the panel brightness");

    for (int v = 61; v <= 65; v++) {
        lv_slider_set_value(slider(), v, LV_ANIM_OFF);
        lv_obj_send_event(slider(), LV_EVENT_VALUE_CHANGED, NULL);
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

static void test_dimmable_badge(void)
{
    reset();
    lv_obj_t *b = s_tiles[0].dimmer_badge;
    EXPECT(lv_obj_is_visible(b), "badge is shown on a dimmable tile");
    EXPECT(lv_obj_get_style_opa(b, LV_PART_MAIN) == LV_OPA_COVER, "badge is opaque");
    EXPECT(!lv_obj_is_visible(s_tiles[1].dimmer_badge), "no badge on a plain tile");
    ui_panel_update_dimmer_badge(0, false);
    EXPECT(!lv_obj_is_visible(b), "badge hides when dimming is removed");
}

static void test_night_mode(void)
{
    reset();
    ui_panel_apply_tile(1, true, "Lamp", false, true, 0);
    ui_panel_set_night_mode(true);
    EXPECT(bg_is(1, lv_color_make(COLOR_TILE_ON_NIGHT)), "ON tile is repainted for night");
    EXPECT(bg_is(2, lv_color_make(COLOR_TILE_OFF)), "OFF tile is unchanged");
    ui_panel_set_night_mode(false);
    EXPECT(bg_is(1, lv_color_make(COLOR_TILE_ON)), "day colour comes back");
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
    ui_panel_build(disp);
    run_ms(100);

    test_connection_overlay();
    test_idle_when_nothing_happens();
    test_layout();
    test_tap();
    test_long_press_opens_dimmer();
    test_long_press_ignored_when_not_dimmable();
    test_wake_does_not_toggle();
    test_dimmer_slider_and_idle_close();
    test_header_brightness();
    test_dimmable_badge();
    test_night_mode();
    test_apply_tile_limits();

    printf("%d/%d assertions passed\n", g_total - g_failures, g_total);
    return g_failures == 0 ? 0 : 1;
}
