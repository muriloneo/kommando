/**
 * simulator/main.c — Kommando UI desktop simulator.
 *
 * Builds the LVGL UI against a desktop window (Win32 or SDL2) so you can iterate on
 * ui_panel.c / ui_state.c without touching any ESP32 hardware.
 *
 * Usage (after cmake build):
 *   ./kommando_sim
 *
 * Keyboard shortcuts:
 *   N  — toggle night mode
 *   C  — cycle connection overlay (connecting / connected)
 *   0–5 — toggle tile 0–5 on/off
 *   +/- — increase / decrease backlight (logged only)
 *   Q / Esc — quit
 */

#include <stdio.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "lvgl.h"
#ifdef _WIN32
#include <windows.h>
#include "src/drivers/windows/lv_windows_display.h"
#include "src/drivers/windows/lv_windows_input.h"
#else
#include "SDL2/SDL.h"
#include "src/drivers/sdl/lv_sdl_window.h"
#include "src/drivers/sdl/lv_sdl_mouse.h"
#endif

#include "ui/ui_panel.h"
#include "ui/ui_state.h"
#include "ui/ui_config.h"

/* ============================================================
   SIMULATOR STATE
   ============================================================ */

static bool  s_screen_active    = true;
static bool  s_hw_sleeping      = false;
static int   s_backlight_pct    = 100;
static bool  s_night_mode       = false;
static bool  s_connected        = true;

/* ============================================================
   PLATFORM CALLBACK IMPLEMENTATIONS (mock)
   ============================================================ */

static bool sim_is_screen_active(void)      { return s_screen_active; }
static bool sim_is_hw_sleeping(void)        { return s_hw_sleeping; }

static void sim_on_screen_touch(void)
{
    if (!s_screen_active) {
        s_screen_active = true;
        printf("[sim] screen wake\n");
    }
}

static void sim_on_tile_tap(int tile_id, bool new_state)
{
    printf("[sim] tile[%d] tap → %s\n", tile_id, new_state ? "ON" : "OFF");
    s_tiles[tile_id].state = new_state;
}

static void sim_on_tile_hold(int tile_id, uint8_t current_level)
{
    printf("[sim] tile[%d] hold (level=%u%%) → open dimmer\n", tile_id, current_level);
    ui_panel_show_dimmer(tile_id, s_tiles[tile_id].name, current_level);
}

static void sim_on_dim_change(int tile_id, uint8_t level_pct)
{
    printf("[sim] tile[%d] dim → %u%%\n", tile_id, level_pct);
    ui_panel_apply_tile(tile_id, s_tiles[tile_id].configured, s_tiles[tile_id].name,
                        s_tiles[tile_id].dimmable, s_tiles[tile_id].state, level_pct);
}

static int sim_get_backlight_pct(void)      { return s_backlight_pct; }

static void sim_brightness_apply(uint8_t pct)
{
    s_backlight_pct = pct;
    printf("[sim] brightness apply → %u%%\n", pct);
}

static void sim_brightness_report(uint8_t pct)
{
    printf("[sim] brightness report (network) → %u%%\n", pct);
}

static void sim_layout_change(uint8_t layout)
{
    printf("[sim] layout → %u (saved on the device)\n", layout);
}

static const ui_platform_cbs_t s_sim_cbs = {
    .is_screen_active      = sim_is_screen_active,
    .is_screen_hw_sleeping = sim_is_hw_sleeping,
    .on_screen_touch       = sim_on_screen_touch,
    .on_tile_tap           = sim_on_tile_tap,
    .on_tile_hold          = sim_on_tile_hold,
    .on_dim_change         = sim_on_dim_change,
    .get_backlight_pct     = sim_get_backlight_pct,
    .on_brightness_apply   = sim_brightness_apply,
    .on_brightness_report  = sim_brightness_report,
    .on_layout_change      = sim_layout_change,
};

/* ============================================================
   DEMO TILE CONFIGURATION
   Sets up a realistic 6-tile layout for UI testing.
   ============================================================ */

static void demo_configure_tiles(void)
{
    static const char *const icons[MAX_TILES] = {
        UI_ICON_BULB, UI_ICON_LAMP, UI_ICON_STRIP, NULL, UI_ICON_KITCHEN, UI_ICON_DOOR,
    };
    for (int i = 0; i < MAX_TILES; i++) s_tiles[i].icon = icons[i];

    /* Tile 0: dimmable ceiling light */
    ui_panel_apply_tile(0, true,  "Ceiling",  true,  true,  75);

    /* Tile 1: simple on/off lamp */
    ui_panel_apply_tile(1, true,  "Floor lamp", false, false, 0);

    /* Tile 2: dimmable strip */
    ui_panel_apply_tile(2, true,  "LED strip", true,  true,  40);

    /* Tile 3: unconfigured (shows placeholder) */
    ui_panel_apply_tile(3, false, "Tile_3",   false, false, 0);

    /* Tile 4: configured, currently off */
    ui_panel_apply_tile(4, true,  "Kitchen",  false, false, 0);

    /* Tile 5: dimmable, off */
    ui_panel_apply_tile(5, true,  "Hallway",  true,  false, 0);
}

/* ============================================================
   KEYBOARD HANDLER  (SDL keycodes equal ASCII for these keys)
   ============================================================ */

static volatile bool s_running = true;

static void handle_key(int key)
{
    switch (key) {
        case 'q': case 27: /* Esc */
            s_running = false;
            break;

        case 'n':
            s_night_mode = !s_night_mode;
            ui_panel_set_night_mode(s_night_mode);
            printf("[sim] night mode → %s\n", s_night_mode ? "ON" : "OFF");
            break;

        case 'c':
            s_connected = !s_connected;
            ui_panel_set_connection_overlay(s_connected, s_connected ? NULL : "Connecting...");
            printf("[sim] connection → %s\n", s_connected ? "connected" : "connecting");
            break;

        case 's':
            ui_panel_show_settings();
            break;

        case '0': case '1': case '2':
        case '3': case '4': case '5': {
            int idx = key - '0';
            ui_panel_apply_tile(idx, s_tiles[idx].configured, s_tiles[idx].name,
                                s_tiles[idx].dimmable, !s_tiles[idx].state, s_tiles[idx].level);
            printf("[sim] keyboard toggle tile[%d] → %s\n", idx, s_tiles[idx].state ? "ON" : "OFF");
            break;
        }

        case '+': case '=':
            s_backlight_pct = (s_backlight_pct < 100) ? s_backlight_pct + 10 : 100;
            printf("[sim] backlight → %d%%\n", s_backlight_pct);
            break;

        case '-':
            s_backlight_pct = (s_backlight_pct > 0) ? s_backlight_pct - 10 : 0;
            printf("[sim] backlight → %d%%\n", s_backlight_pct);
            break;

        default:
            break;
    }
}

#ifdef _WIN32
/*
 * Runs on the window's thread, ahead of LVGL's own window procedure. Closing
 * the window ends our loop instead of destroying the display under LVGL.
 */
static WNDPROC s_lvgl_wndproc;

static LRESULT CALLBACK sim_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_CLOSE) {
        s_running = false;
        return 0;
    }
    if (msg == WM_CHAR) {
        int key = (int)wp;
        if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
        lv_lock();
        handle_key(key);
        lv_unlock();
        return 0;
    }
    if (msg == WM_PAINT) {
        /* LVGL's driver ignores this: redraw, e.g. after a minimize */
        lv_lock();
        lv_obj_invalidate(lv_screen_active());
        lv_unlock();
    }
    /* Keep a drag alive outside the window, or its release is never seen */
    if (msg == WM_LBUTTONDOWN) SetCapture(hwnd);
    if (msg == WM_LBUTTONUP) ReleaseCapture();
    return CallWindowProcW(s_lvgl_wndproc, hwnd, msg, wp, lp);
}
#else
/*
 * LVGL's SDL driver pumps the SDL event queue itself. Filter the events rather
 * than polling here too, which would steal mouse events from LVGL. Closing the
 * window is kept from LVGL, whose own quit path crashes, and ends our loop.
 */
static int event_filter(void *userdata, SDL_Event *e)
{
    (void)userdata;
    if (e->type == SDL_QUIT ||
        (e->type == SDL_WINDOWEVENT && e->window.event == SDL_WINDOWEVENT_CLOSE)) {
        s_running = false;
        return 0;
    }
    if (e->type == SDL_KEYDOWN) {
        handle_key(e->key.keysym.sym);
    }
    return 1;
}
#endif

/* ============================================================
   MAIN
   ============================================================ */

int main(int argc, char *argv[])
{
    (void)argc; (void)argv;

#ifdef _WIN32
    /* No console of our own: log to the terminal we were started from, if any */
    if (!GetStdHandle(STD_OUTPUT_HANDLE) && AttachConsole(ATTACH_PARENT_PROCESS)) {
        SetConsoleOutputCP(CP_UTF8);
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
    }
#endif

    /* --- LVGL init --- */
    lv_init();

#ifdef _WIN32
    /* --- Win32 display, 172×320 at 2× zoom. Must not hold lv_lock here. --- */
    lv_display_t *disp = lv_windows_create_display(L"Kommando UI Simulator",
                                                   LCD_H_RES, LCD_V_RES, 200, false, true);
    if (!disp) {
        fprintf(stderr, "[sim] could not create the window\n");
        return 1;
    }
    /* The driver allocates its buffer from a timer. A UI built before that
     * misses its first refresh and the window stays blank. */
    while (!lv_display_get_buf_active(disp)) {
        lv_timer_handler();
        Sleep(5);
    }
    lv_lock();
    lv_windows_acquire_pointer_indev(disp);
#else
    /* --- SDL2 display (matches real panel resolution 172×320) --- */
    lv_display_t *disp = lv_sdl_window_create(LCD_H_RES, LCD_V_RES);
    lv_sdl_window_set_title(disp, "Kommando UI Simulator");
    /* 2× zoom so the narrow panel is readable on a desktop monitor */
    lv_sdl_window_set_zoom(disp, 2.0f);

    /* --- SDL2 mouse/touch input --- */
    lv_indev_t *mouse = lv_sdl_mouse_create();
    (void)mouse;
#endif

    /* --- Wire platform callbacks and build the UI --- */
    ui_panel_init(&s_sim_cbs);
    ui_panel_build(disp);

    /* --- Apply demo tile layout (after build, so it isn't clobbered) --- */
    demo_configure_tiles();

    /* Start in "connected" state (hide spinner) */
    ui_panel_set_connection_overlay(true, NULL);

    printf("[sim] Kommando UI Simulator running (%dx%d @ 2x zoom)\n", LCD_H_RES, LCD_V_RES);
    printf("[sim] Keys: N=night  C=connection  S=settings  0-5=toggle tile  +/-=brightness  Q/Esc=quit\n");

    /* --- Main event loop --- */
#ifdef _WIN32
    HWND hwnd = lv_windows_get_display_window_handle(disp);
    s_lvgl_wndproc = (WNDPROC)GetWindowLongPtrW(hwnd, GWLP_WNDPROC);
    SetWindowLongPtrW(hwnd, GWLP_WNDPROC, (LONG_PTR)sim_wndproc);
    lv_unlock();
    while (s_running) {
        uint32_t time_till_next = lv_timer_handler();
        Sleep(time_till_next > 10 ? 10 : time_till_next);
    }
#else
    SDL_SetEventFilter(event_filter, NULL);
    while (s_running) {
        /* LVGL timer handler (runs animations, redraws, etc.) */
        uint32_t time_till_next = lv_timer_handler();
        SDL_Delay(time_till_next > 10 ? 10 : (uint32_t)time_till_next);
    }

    lv_sdl_quit();
    SDL_Quit();
#endif
    return 0;
}
