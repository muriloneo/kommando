idf_component_register(
    SRCS
        "main.c"
        "backlight.c"
        "tiles.c"
        "commands.c"
        "commands_parse.c"
        "commands_dedupe.c"
        "display.c"
        "screen_timeout.c"
        "ui/ui_panel.c"
        "ui/ui_state.c"
        "ui/ui_theme.c"
        "ui/fonts/ui_font_12.c"
        "ui/fonts/ui_font_14.c"
        "ui/fonts/ui_font_18.c"
        "ui/fonts/ui_font_36.c"
        "ui/fonts/ui_font_icons.c"
        "zigbee.c"
        "led.c"
        "button.c"
        "power.c"
    INCLUDE_DIRS "."
    REQUIRES
        app_update
        esp_timer
        driver
        esp_hw_support
        led_strip
        nvs_flash
        esp_lcd
        esp_driver_spi
        esp_driver_i2c
        esp_driver_gpio
        esp_driver_ledc
    PRIV_REQUIRES
        nvs_flash
        esp_driver_uart
        ieee802154
)

# ESP32-C6 Super Mini pins (see config.h):
#   idf.py -B build-supermini -DKOMMANDO_BOARD_SUPER_MINI=1 build
if(KOMMANDO_BOARD_SUPER_MINI)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE KOMMANDO_BOARD_SUPER_MINI=1)
endif()
