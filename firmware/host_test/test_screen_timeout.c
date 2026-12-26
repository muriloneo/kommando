/*
 * Pure-C tests for screen_timeout.
 */
#include "screen_timeout.h"

#include <stdio.h>

static int g_failures = 0;
static int g_total    = 0;

#define EXPECT_NEXT(state, touched, idle, dim, sleep, want, msg) do { \
    g_total++; \
    int _got = (int)screen_timeout_next(state, touched, idle, dim, sleep); \
    if (_got != (int)(want)) { \
        g_failures++; \
        fprintf(stderr, "FAIL %s:%d  %s (got %d, want %d)\n", \
                __FILE__, __LINE__, msg, _got, (int)(want)); \
    } \
} while (0)

static void test_dims_after_timeout(void)
{
    EXPECT_NEXT(SCREEN_ACTIVE, false, 0,  30, 300, SCREEN_ACTIVE, "just touched");
    EXPECT_NEXT(SCREEN_ACTIVE, false, 29, 30, 300, SCREEN_ACTIVE, "before the timeout");
    EXPECT_NEXT(SCREEN_ACTIVE, false, 30, 30, 300, SCREEN_DIMMED, "at the timeout");
}

static void test_sleeps_after_dimming(void)
{
    EXPECT_NEXT(SCREEN_DIMMED, false, 299, 30, 300, SCREEN_DIMMED, "before the sleep timeout");
    EXPECT_NEXT(SCREEN_DIMMED, false, 300, 30, 300, SCREEN_SLEEP,  "at the sleep timeout");
    EXPECT_NEXT(SCREEN_ACTIVE, false, 999, 30, 300, SCREEN_DIMMED, "never skips DIMMED");
    EXPECT_NEXT(SCREEN_DIMMED, false, 60,  60, 10,  SCREEN_SLEEP,  "sleep shorter than dim");
    EXPECT_NEXT(SCREEN_DIMMED, false, 999, 30, 300, SCREEN_SLEEP,  "sleeps late, once an update stops holding it");
}

static void test_touch_wakes(void)
{
    EXPECT_NEXT(SCREEN_DIMMED, true,  0,   30, 300, SCREEN_ACTIVE, "touch wakes from dim");
    EXPECT_NEXT(SCREEN_DIMMED, false, 5,   30, 300, SCREEN_ACTIVE, "recent touch wakes from dim");
    EXPECT_NEXT(SCREEN_SLEEP,  true,  0,   30, 300, SCREEN_ACTIVE, "touch wakes from sleep");
    EXPECT_NEXT(SCREEN_SLEEP,  false, 999, 30, 300, SCREEN_SLEEP,  "stays asleep untouched");
}

static void test_zero_means_never(void)
{
    EXPECT_NEXT(SCREEN_ACTIVE, false, 0,      0,  300, SCREEN_ACTIVE, "dim 0: stays on at once");
    EXPECT_NEXT(SCREEN_ACTIVE, false, 100000, 0,  300, SCREEN_ACTIVE, "dim 0: stays on for good");
    EXPECT_NEXT(SCREEN_DIMMED, false, 100,    0,  300, SCREEN_ACTIVE, "dim set to 0 while dimmed");
    EXPECT_NEXT(SCREEN_DIMMED, false, 100000, 30, 0,   SCREEN_DIMMED, "sleep 0: never sleeps");
}

static void test_changed_timeout_applies(void)
{
    EXPECT_NEXT(SCREEN_DIMMED, false, 40, 60, 300, SCREEN_ACTIVE, "longer timeout undims");
    EXPECT_NEXT(SCREEN_ACTIVE, false, 40, 20, 300, SCREEN_DIMMED, "shorter timeout dims");
}

int main(void)
{
    test_dims_after_timeout();
    test_sleeps_after_dimming();
    test_touch_wakes();
    test_zero_means_never();
    test_changed_timeout_applies();
    printf("%d/%d assertions passed\n", g_total - g_failures, g_total);
    return g_failures == 0 ? 0 : 1;
}
