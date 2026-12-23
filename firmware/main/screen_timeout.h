/*
 * Copyright (C) 2026 Murilo Freire
 *
 * This file is part of Kommando firmware.
 *
 * screen_timeout.h — Pure-C rules for dimming and sleeping the screen.
 *
 * No ESP-IDF deps. Host-testable.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef enum { SCREEN_ACTIVE, SCREEN_DIMMED, SCREEN_SLEEP } screen_state_t;

/*
 * Returns the state that follows `state`.
 *
 * touched  the panel was touched since the previous call
 * idle_s   seconds since the last touch
 * dim_s    idle seconds before dimming  (0 = never dim)
 * sleep_s  idle seconds before sleeping (0 = never sleep)
 *
 * Sleep is only reached from DIMMED, so dim_s = 0 keeps the screen on.
 */
screen_state_t screen_timeout_next(screen_state_t state, bool touched,
                                   uint32_t idle_s, uint16_t dim_s,
                                   uint16_t sleep_s);
