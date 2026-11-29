/* Generate UTC moving averages by visiting records through the public store API. */
#include "report.h"
#include "clock.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <time.h>

/* A circular buffer holds only the requested window, independent of the tree. */
struct report_context {
    double *values;
    size_t window;
    size_t filled;   /* Warmup count; never exceeds window. */
    size_t next;     /* Oldest slot when full, otherwise the next unused slot. */
    unsigned cadence; /* Readings since the previous tenth-reading boundary. */
    double sum;      /* Sum of exactly the filled valid slots. */
    FILE *output;
    int failed;      /* Stop callback work after a conversion or output failure. */
};

/* UTC conversion uses the timestamp of the latest reading in this window. */
static int print_average(struct report_context *context, time_t timestamp)
{
    char text[32];
    if (clock_format_utc(timestamp, text, sizeof text) != 0) {
        return -1;
    }
    return fprintf(context->output, "%s average=%.4f\n", text,
                   context->sum / (double)context->window) < 0 ? -1 : 0;
}

/* Update the rolling sum before replacing the oldest value in a full window. */
static void add_reading(const record_t *record, void *data)
{
    struct report_context *context = data;
    double value = record->reading.temp_c;
    if (context->failed) {
        return;
    }
    if (!isfinite(value)) {
        context->failed = 1;
        return;
    }
    if (context->filled == context->window) {
        context->sum -= context->values[context->next];
    } else {
        context->filled++;
    }
    context->values[context->next] = value;
    context->sum += value;
    context->next++;
    if (context->next == context->window) {
        context->next = 0;
    }

    /* A bounded cadence counter avoids overflowing a total-reading counter. */
    context->cadence++;
    if (context->cadence == REPORT_INTERVAL) {
        context->cadence = 0;
        if (context->filled == context->window &&
            print_average(context, record->reading.timestamp) != 0) {
            context->failed = 1;
        }
    }
}

/* Read records only through store.h; no private tree representation is used. */
int report_write(const store_t *store, size_t window_size, FILE *output)
{
    if (store == NULL || output == NULL || window_size == 0 ||
        window_size > SIZE_MAX / sizeof(double)) {
        return -1;
    }
    if (ferror(output)) {
        return -1;
    }
    /* Incomplete windows have no report, so no buffer allocation is needed. */
    if (store_count(store) < window_size) {
        return 0;
    }
    struct report_context context = {
        .window = window_size,
        .output = output
    };
    context.values = malloc(window_size * sizeof *context.values);
    if (context.values == NULL) {
        return -1;
    }
    store_visit(store, add_reading, &context);
    free(context.values);
    /* Flush to detect buffered write failures without closing the caller's file. */
    if (context.failed || fflush(output) == EOF) {
        return -1;
    }
    return 0;
}
