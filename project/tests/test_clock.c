/* Check actual application clock helpers against independently known UTC dates. */
#include "clock.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Verify both timestamp arithmetic and the exact text consumed by trace/report. */
static void expect_time(uintmax_t start, uintmax_t tick, const char *expected)
{
    time_t now;
    char text[32];
    assert(clock_timestamp(start, tick, &now) == 0);
    assert(clock_format_utc(now, text, sizeof text) == 0);
    assert(strcmp(text, expected) == 0);
}

/* The timestamp fixtures are Unix seconds, independent of local timezone. */
int main(void)
{
    expect_time(1791273600, 0, "2026-10-06 08:00:00");
    expect_time(1791273600, 59, "2026-10-06 08:00:59");
    expect_time(1791331199, 1, "2026-10-07 00:00:00");
    expect_time(1803859199, 0, "2027-02-28 23:59:59");
    expect_time(1803859199, 1, "2027-03-01 00:00:00");
    time_t now;
    char tiny[4];
    assert(clock_timestamp(UINTMAX_MAX, 1, &now) == -1);
    assert(clock_timestamp(UINTMAX_MAX - 119, 0, &now) == -1);
    assert(clock_timestamp(0, 0, NULL) == -1);
    assert(clock_format_utc(0, NULL, 32) == -1);
    assert(clock_format_utc(0, tiny, sizeof tiny) == -1);
    puts("PASS: UTC clock boundaries and overflow checks");
    return 0;
}
