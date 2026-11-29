/* Scenario replay connects hardware, decisions, storage, and report modules. */
#include "aux.h"
#include "report.h"
#include "iom361_r4.h"
#include "../hw01/bits.h"
#include "clock.h"
#include "status.h"
#include <ctype.h>
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

/* Rows describe input changes; tick zero is required to define initial inputs. */
struct scenario_row {
    uintmax_t tick;   /* Elapsed seconds, not the absolute Unix timestamp. */
    float temp;
    float humidity;
    uint32_t switches; /* Only hardware bit 0 enables this thermostat. */
};

/* All owned runtime resources are released by main, including on failure. */
struct application {
    uint32_t *base;
    store_t *store;
    aux_t *stats;
    fsm_controller_t controller;
    int report_mode; /* Suppress per-tick traces when generating the report. */
};

/* Strip inline comments, skip blank lines, and reject oversized input lines.
   Return 1 for a data line, 0 for EOF, and -1 for an input error. */
static int read_line(FILE *input, char *line, size_t size)
{
    while (fgets(line, (int)size, input) != NULL) {
        if (strchr(line, '\n') == NULL && !feof(input)) {
            return -1;
        }
        char *comment = strchr(line, '#');
        if (comment != NULL) {
            *comment = '\0';
        }
        char *text = line;
        while (isspace((unsigned char)*text)) {
            text++;
        }
        if (*text != '\0') {
            return 1;
        }
    }
    return ferror(input) ? -1 : 0;
}

/* Parse a complete nonnegative integer token with explicit overflow checking. */
static int parse_integer(const char *text, int base, uintmax_t *value)
{
    if (*text == '-' || *text == '+') {
        return -1;
    }
    char *end;
    errno = 0;
    *value = strtoumax(text, &end, base);
    return errno != 0 || end == text || *end != '\0' ? -1 : 0;
}

/* Reject trailing junk, overflow, and NaN/infinity in sensor inputs. */
static int parse_float(const char *text, float *value)
{
    char *end;
    errno = 0;
    *value = strtof(text, &end);
    return errno != 0 || end == text || *end != '\0' || !isfinite(*value) ? -1 : 0;
}

/* Start must precede any data rows and contain exactly one timestamp. */
static int read_start(FILE *input, uintmax_t *start)
{
    char line[512], label[32], value[64], extra[2];
    time_t checked;
    if (read_line(input, line, sizeof line) != 1 ||
        sscanf(line, "%31s %63s %1s", label, value, extra) != 2 ||
        strcmp(label, "start") != 0 || parse_integer(value, 10, start) != 0) {
        return -1;
    }
    return clock_timestamp(*start, 0, &checked);
}

/* Read exactly four tokens; hexadecimal switches must fit the register width. */
static int read_row(FILE *input, struct scenario_row *row)
{
    char line[512], tick[64], temp[64], humidity[64], switches[64], extra[2];
    int result = read_line(input, line, sizeof line);
    if (result != 1) {
        return result;
    }
    uintmax_t bits;
    if (sscanf(line, "%63s %63s %63s %63s %1s", tick, temp, humidity,
               switches, extra) != 4 ||
        parse_integer(tick, 10, &row->tick) != 0 ||
        parse_float(temp, &row->temp) != 0 ||
        parse_float(humidity, &row->humidity) != 0 ||
        parse_integer(switches, 16, &bits) != 0 || bits > UINT32_MAX) {
        return -1;
    }
    row->switches = (uint32_t)bits;
    return 1;
}

/* Each state gets a distinct RGB color: OFF white, heat red, cool blue, delay yellow. */
static int write_outputs(struct application *app)
{
    static const uint8_t colors[FSM_STATE_COUNT][3] = {
        {32, 32, 32}, {255, 0, 0}, {0, 0, 255}, {255, 255, 0}
    };
    const uint8_t *color = colors[app->controller.state];
    int rc;
    iom361_writeReg(app->base, LEDS_REG, app->controller.leds, &rc);
    if (rc != 0) {
        return -1;
    }
    uint32_t rgb = build_rgb_reg(1, color[0], color[1], color[2]);
    iom361_writeReg(app->base, RGB_LED_REG, rgb, &rc);
    return rc == 0 ? 0 : -1;
}

/* Trace the post-transition state using UTC, independent of the host timezone. */
static int print_trace(const record_t *record, uint32_t leds)
{
    static const char *const names[] = {"OFF", "HEATING", "COOLING", "LOCKOUT"};
    char text[32];
    if (clock_format_utc(record->reading.timestamp, text, sizeof text) != 0) {
        return -1;
    }
    return printf("%s state=%s temp=%.1f rh=%.1f leds=0x%" PRIX32
                  " status=0x%08" PRIX32 "\n", text, names[record->state],
                  (double)record->reading.temp_c, (double)record->reading.rh_pct,
                  leds, record->status) < 0 ? -1 : 0;
}

/* Inject the world, read the board, decide, drive outputs, and record one tick. */
static int run_tick(struct application *app, const struct scenario_row *row, time_t now)
{
    _iom361_set_sensor1(row->temp, row->humidity);
    _iom361_set_switches(row->switches);
    record_t record;
    if (sensor_read(app->base, now, &record.reading) != 0) {
        return -1;
    }
    int rc;
    uint32_t switches = iom361_readReg(app->base, SWITCHES_REG, &rc);
    if (rc != 0) {
        return -1;
    }
    fsm_event_t event = fsm_determine_event(app->controller.state,
        record.reading.temp_c, (int)get_field(switches, 0, 1), now,
        app->controller.lockout_until);
    fsm_transition_t transition = fsm_get_transition(app->controller.state, event);
    if (fsm_apply_transition(&app->controller, transition, now) != 0 ||
        write_outputs(app) != 0) {
        return -1;
    }
    record.state = app->controller.state;
    record.status = status_pack(app->controller.state, app->controller.leds, switches);
    if (store_insert(app->store, &record) != 0 ||
        aux_update(app->stats, record.state, record.reading.temp_c) != 0) {
        return -1;
    }
    return app->report_mode ? 0 : print_trace(&record, app->controller.leds);
}

/* One-row lookahead holds inputs through gaps and ends at the final listed tick. */
static int replay(FILE *input, struct application *app)
{
    uintmax_t start;
    struct scenario_row current, next;
    if (read_start(input, &start) != 0 || read_row(input, &current) != 1 ||
        current.tick != 0) {
        return -1;
    }
    int more = read_row(input, &next);
    uintmax_t tick = 0;
    for (;;) {
        if (more < 0 || (more == 1 && next.tick <= current.tick)) {
            return -1;
        }
        time_t now;
        if (clock_timestamp(start, tick, &now) != 0 || run_tick(app, &current, now) != 0) {
            return -1;
        }
        if (more == 0) {
            return 0;
        }
        tick++;
        if (tick == next.tick) {
            current = next;
            more = read_row(input, &next);
        }
    }
}

/* Initialize the board and all software resources; main handles partial cleanup. */
static int initialize(struct application *app)
{
    int rc;
    app->base = iom361_initialize(1, 2, &rc);
    if (app->base == NULL || rc != 0) {
        return -1;
    }
    iom361_set_display(false);
    app->store = store_create();
    app->stats = aux_create();
    return app->store != NULL && app->stats != NULL ?
        fsm_controller_init(&app->controller) : -1;
}

/* Keep diagnostics on stderr so trace/report stdout can be compared directly. */
int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "--report") != 0)) {
        fprintf(stderr, "Usage: %s scenario.txt [--report]\n", argv[0]);
        return EXIT_FAILURE;
    }
    FILE *input = fopen(argv[1], "r");
    if (input == NULL) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }
    struct application app = {.report_mode = argc == 3};
    int result = initialize(&app);
    if (result == 0) {
        result = replay(input, &app);
    }
    if (result == 0 && app.report_mode) {
        result = report_write(app.store, REPORT_DEFAULT_WINDOW, stdout);
    }
    /* Close input and flush output independently so neither error skips cleanup. */
    int close_failed = fclose(input) == EOF;
    int flush_failed = fflush(stdout) == EOF;
    if (close_failed || flush_failed) {
        result = -1;
    }
    store_destroy(app.store);
    aux_destroy(app.stats);
    if (result != 0) {
        fputs("Error: initialization, scenario replay, or output failed.\n", stderr);
    }
    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
