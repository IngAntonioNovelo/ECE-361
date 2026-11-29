/* Record ordering depends only on timestamps, never temperature or state. */
#include "store.h"
#include <assert.h>
#include <stdio.h>

/* Equal timestamps compare equal regardless of the remaining record fields. */
int main(void)
{
    record_t early = {.reading = {.timestamp = 100}};
    record_t late = {.reading = {.timestamp = 200}};
    record_t equal = {.reading = {.timestamp = 100, .temp_c = 99.0f}};
    assert(record_compare(&early, &late) == -1);
    assert(record_compare(&late, &early) == 1);
    assert(record_compare(&early, &equal) == 0);
    puts("PASS: timestamp comparison");
    return 0;
}
