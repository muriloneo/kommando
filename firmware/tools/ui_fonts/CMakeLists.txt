# Regenerates main/ui/fonts. Only needed when an icon or a font size changes:
#   cmake -S . -B build && cmake --build build
#   <ui_fonts> path/to/Inter_500Medium.ttf ../../main/ui/fonts
cmake_minimum_required(VERSION 3.16)
project(ui_fonts C)
set(CMAKE_C_STANDARD 11)
set(LVGL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../managed_components/lvgl__lvgl")
file(GLOB_RECURSE LVGL_SOURCES "${LVGL_DIR}/src/*.c")
list(FILTER LVGL_SOURCES EXCLUDE REGEX ".*/(evdev|libinput|nuttx|opengles|qnx|uefi|wayland|x11|windows)/.*")
add_executable(ui_fonts ui_fonts.c ${LVGL_SOURCES})
target_compile_definitions(ui_fonts PRIVATE LV_CONF_INCLUDE_SIMPLE)
target_include_directories(ui_fonts PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}" "${LVGL_DIR}")
if(MSVC)
    target_compile_definitions(ui_fonts PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(ui_fonts PRIVATE /utf-8 /MP /wd5287)
else()
    target_link_libraries(ui_fonts PRIVATE m)
endif()
