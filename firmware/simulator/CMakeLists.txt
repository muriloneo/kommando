cmake_minimum_required(VERSION 3.16)
project(kommando_sim C)
set(CMAKE_C_STANDARD 11)

# ============================================================
# Window backend: LVGL's own Win32 driver on Windows, SDL2 elsewhere
# ============================================================
if(NOT WIN32)
    find_package(SDL2 REQUIRED)
endif()

# ============================================================
# LVGL source tree
# ============================================================
set(LVGL_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../managed_components/lvgl__lvgl")

# Collect all LVGL C files, then strip platform-specific drivers we don't use
file(GLOB_RECURSE LVGL_SOURCES "${LVGL_DIR}/src/*.c")
list(FILTER LVGL_SOURCES EXCLUDE REGEX ".*/(evdev|libinput|nuttx|opengles|qnx|uefi|wayland|x11)/.*")
if(NOT WIN32)
    list(FILTER LVGL_SOURCES EXCLUDE REGEX ".*/windows/.*")
endif()

# ============================================================
# Simulator executable
# ============================================================
add_executable(kommando_sim
    main.c
    ../main/ui/ui_panel.c
    ../main/ui/ui_state.c
    ../main/ui/ui_theme.c
    ../main/ui/fonts/ui_font_12.c
    ../main/ui/fonts/ui_font_14.c
    ../main/ui/fonts/ui_font_18.c
    ../main/ui/fonts/ui_font_36.c
    ../main/ui/fonts/ui_font_icons.c
    ${LVGL_SOURCES}
)

# Tell LVGL to look for lv_conf.h relative to the source root (this directory)
target_compile_definitions(kommando_sim PRIVATE
    LV_CONF_INCLUDE_SIMPLE       # LVGL will do: #include "lv_conf.h"
)

target_include_directories(kommando_sim PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"   # lv_conf.h lives here
    "${LVGL_DIR}"                   # lvgl.h
    "${LVGL_DIR}/src"               # driver sub-headers
    "../main"                       # ui/ui_panel.h, ui/ui_state.h, ui/ui_config.h
)

if(NOT WIN32)
    target_link_libraries(kommando_sim PRIVATE SDL2::SDL2)
endif()

# Windowed program: starting it does not open a terminal
if(WIN32)
    set_target_properties(kommando_sim PROPERTIES WIN32_EXECUTABLE ON)
endif()
if(MSVC)
    target_link_options(kommando_sim PRIVATE /ENTRY:mainCRTStartup)   # keep plain main()
endif()

# The sources are UTF-8; /MP compiles in parallel; C5287 is LVGL-internal enum noise
if(MSVC)
    target_compile_options(kommando_sim PRIVATE /utf-8 /MP /wd5287)
endif()

# Silence LVGL's internal deprecation noise on GCC/Clang
if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(kommando_sim PRIVATE -Wno-deprecated-declarations)
endif()

# ============================================================
# Build instructions (printed when CMake configures)
# ============================================================
message(STATUS "")
message(STATUS "Kommando UI Simulator targets:")
message(STATUS "  cmake --build . --target kommando_sim")
message(STATUS "On Windows (Visual Studio Build Tools, no SDL2 needed):")
message(STATUS "  .\\Debug\\kommando_sim.exe")
message(STATUS "On Linux/macOS (SDL2 from package manager):")
message(STATUS "  ./kommando_sim")
message(STATUS "")
