/* Shared UTC timestamp arithmetic and formatting; no wall clock is read. */
#ifndef PROJECT_CLOCK_H
#define PROJECT_CLOCK_H

#include <inttypes.h>
#include <stddef.h>
#include <time.h>

/* Convert nonnegative scenario start + tick to time_t, reserving 120 seconds
   for a compressor deadline. Return 0 on success or -1 on overflow/NULL output. */
int clock_timestamp(uintmax_t start, uintmax_t tick, time_t *now);
/* Format UTC as YYYY-MM-DD HH:MM:SS. The buffer needs at least 20 bytes.
   Return 0 on success or -1 on NULL, insufficient space, or conversion failure. */
int clock_format_utc(time_t timestamp, char *text, size_t size);

#endif
