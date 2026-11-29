/* Sensor readings use UTC timestamps, Celsius, and percent relative humidity. */
#ifndef SENSOR_H
#define SENSOR_H

#include <stdint.h>
#include <time.h>

/* One timestamped sensor reading. */
typedef struct {
	time_t timestamp; /* Scenario start plus elapsed ticks, in UTC Unix seconds. */
	float temp_c;     /* Rounded to the nearest tenth of a degree Celsius. */
	float rh_pct;     /* Rounded to the nearest tenth of percent RH. */
} reading_t;

/*
 * Read temperature and humidity from iom361.
 *
 * Returns 0 on success, -1 on failure.
 * On failure, *out is left unchanged.
 */
int sensor_read(
	uint32_t *base,
	time_t timestamp,
	reading_t *out
);

#endif
