/* Scenario time advances deterministically; host timezone never affects output. */
#include "clock.h"
#include "fsm.h"
#include <stdint.h>

/* Check timestamp additions before conversion or compressor-deadline arithmetic.
   Scenarios use nonnegative Unix seconds; reserve 120 seconds for lockout. */
int clock_timestamp(uintmax_t start, uintmax_t tick, time_t *now)
{
    if (now == NULL || tick > UINTMAX_MAX - start || start + tick > UINTMAX_MAX - FSM_LOCKOUT_TICKS) {
        return -1;
    }
    uintmax_t seconds = start + tick;
    time_t deadline = (time_t)(seconds + FSM_LOCKOUT_TICKS);
    *now = (time_t)seconds;
    if (*now < (time_t)0 || deadline < (time_t)0 ||
        (uintmax_t)*now != seconds ||
        (uintmax_t)deadline != seconds + FSM_LOCKOUT_TICKS) {
        return -1;
    }
    return 0;
}

/* gmtime supplies UTC; consume its static result before any later conversion. */
int clock_format_utc(time_t timestamp, char *text, size_t size)
{
    if (text == NULL || size < 20) {
        return -1;
    }
    struct tm *utc = gmtime(&timestamp);
    return utc != NULL && strftime(text, size, "%Y-%m-%d %H:%M:%S", utc) != 0
        ? 0 : -1;
}
