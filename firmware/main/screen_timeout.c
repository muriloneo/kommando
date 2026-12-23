/*
 * Copyright (C) 2026 Murilo Freire
 *
 * This file is part of Kommando firmware.
 *
 * screen_timeout.c — see header.
 */
#include "screen_timeout.h"

screen_state_t screen_timeout_next(screen_state_t state, bool touched,
                                   uint32_t idle_s, uint16_t dim_s,
                                   uint16_t sleep_s)
{
    switch (state) {
    case SCREEN_ACTIVE:
        return (dim_s != 0 && idle_s >= dim_s) ? SCREEN_DIMMED : SCREEN_ACTIVE;

    case SCREEN_DIMMED:
        if (touched || dim_s == 0 || idle_s < dim_s) return SCREEN_ACTIVE;
        return (sleep_s != 0 && idle_s >= sleep_s) ? SCREEN_SLEEP : SCREEN_DIMMED;

    case SCREEN_SLEEP:
        return touched ? SCREEN_ACTIVE : SCREEN_SLEEP;
    }
    return SCREEN_ACTIVE;
}
