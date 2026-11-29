/* Verify full output text for report warmup, cadence, sliding, and errors. */
#include "report.h"
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

/* Insert descending timestamps to ensure the report follows store traversal. */
static store_t *make_store(int count)
{
    store_t *store = store_create();
    assert(store != NULL);
    for (int i = count; i >= 1; i--) {
        record_t record = {.reading = {i, (float)i, 45.0f}};
        assert(store_insert(store, &record) == 0);
    }
    return store;
}

/* Compare the complete emitted text, including cadence, timestamps, and EOF. */
static void expect_report(int count, size_t window, const char *expected)
{
    store_t *store = make_store(count);
    FILE *output = tmpfile();
    assert(output != NULL);
    assert(report_write(store, window, output) == 0);
    rewind(output);
    char text[1024];
    size_t length = fread(text, 1, sizeof text - 1, output);
    text[length] = '\0';
    assert(!ferror(output) && feof(output));
    assert(strcmp(text, expected) == 0);
    assert(store_count(store) == (size_t)count);
    assert(fclose(output) == 0);
    store_destroy(store);
}

/* Invalid requests return errors without printing fabricated averages. */
static void test_errors(void)
{
    store_t *store = make_store(10);
    FILE *output = tmpfile();
    assert(output != NULL);
    assert(report_write(NULL, 1, output) == -1);
    assert(report_write(store, 1, NULL) == -1);
    assert(report_write(store, 0, output) == -1);
    assert(report_write(store, SIZE_MAX, output) == -1);
    record_t bad = {.reading = {11, NAN, 0.0f}};
    assert(store_insert(store, &bad) == 0);
    assert(report_write(store, 1, output) == -1);
    assert(fclose(output) == 0);
    store_destroy(store);
}

/* Cover warmup, exact fullness, a one-reading slide, wraparound, and cadence. */
int main(void)
{
    expect_report(0, 30, "");
    expect_report(29, 30, "");
    expect_report(30, REPORT_DEFAULT_WINDOW,
                  "1970-01-01 00:00:30 average=15.5000\n");
    expect_report(40, 30,
                  "1970-01-01 00:00:30 average=15.5000\n"
                  "1970-01-01 00:00:40 average=25.5000\n");
    /* W=9 becomes full at reading 9; reading 10 uses values 2 through 10. */
    expect_report(9, 9, "");
    expect_report(10, 9, "1970-01-01 00:00:10 average=6.0000\n");
    expect_report(20, 1,
                  "1970-01-01 00:00:10 average=10.0000\n"
                  "1970-01-01 00:00:20 average=20.0000\n");
    test_errors();
    puts("PASS: moving-average windows, cadence, output, and errors");
    return 0;
}
