/* Verify record ownership, search order, AVL balance, and empty/NULL behavior. */
#include "store.h"
#include <assert.h>
#include <stdio.h>

/* Track the next expected timestamp and all records seen by the callback. */
struct walk {
    time_t next;
    size_t count;
};

/* Validate ordering and copied payloads, not merely the number of callbacks. */
static void check_record(const record_t *record, void *context)
{
    struct walk *walk = context;
    assert(record->reading.timestamp == walk->next);
    assert(record->reading.temp_c == (float)walk->next);
    assert(record->reading.rh_pct == 45.0f);
    assert(record->state == FSM_HEATING);
    assert(record->status == 17u);
    walk->next++;
    walk->count++;
}

/* Build ordered inputs in either direction to exercise both rotation directions. */
static void test_ordered(int descending)
{
    store_t *store = store_create();
    assert(store != NULL);
    assert(store_count(store) == 0 && store_height(store) == 0);
    assert(store_find(store, 0) == NULL);
    struct walk walk = {0, 0};
    store_visit(store, check_record, &walk);
    assert(walk.count == 0);
    for (int i = 0; i < 100; i++) {
        int key = descending ? 99 - i : i;
        record_t record = {{key, (float)key, 45.0f}, FSM_HEATING, 17u};
        assert(store_insert(store, &record) == 0);
        assert(store_count(store) == (size_t)i + 1);
        if (i < 2) {
            assert(store_height(store) == (size_t)i + 1);
        }
    }
    /* A balanced 100-node tree is shallow, rather than a 100-node chain. */
    assert(store_height(store) >= 7 && store_height(store) <= 10);
    const record_t *saved = store_find(store, 50);
    assert(saved != NULL && saved->reading.temp_c == 50.0f);
    record_t duplicate = {.reading = {.timestamp = 50, .temp_c = -1.0f}};
    assert(store_insert(store, &duplicate) == 1);
    assert(store_count(store) == 100);
    assert(store_find(store, 50) == saved && saved->reading.temp_c == 50.0f);
    assert(store_find(store, 100) == NULL);
    store_visit(store, check_record, &walk);
    assert(walk.count == 100);
    store_visit(store, NULL, NULL);
    store_destroy(store);
}

/* Zigzag insertions require double rotations; later inserts preserve pointers. */
static void test_zigzag(void)
{
    const int keys[2][3] = {{30, 10, 20}, {10, 30, 20}};
    for (size_t i = 0; i < 2; i++) {
        store_t *store = store_create();
        assert(store != NULL);
        record_t record = {.reading = {.timestamp = keys[i][0]}};
        assert(store_insert(store, &record) == 0);
        const record_t *saved = store_find(store, keys[i][0]);
        for (size_t j = 1; j < 3; j++) {
            record.reading.timestamp = keys[i][j];
            assert(store_insert(store, &record) == 0);
        }
        assert(store_height(store) == 2);
        assert(store_find(store, keys[i][0]) == saved);
        assert(store_find(store, 20) != NULL);
        store_destroy(store);
    }
}

/* Exercise NULL handling, empty destruction, ordered growth, and rotations. */
int main(void)
{
    record_t record = {.reading = {.timestamp = 1}};
    assert(store_insert(NULL, &record) == -1);
    assert(store_find(NULL, 1) == NULL);
    assert(store_count(NULL) == 0 && store_height(NULL) == 0);
    store_visit(NULL, check_record, NULL);
    store_destroy(NULL);
    store_t *empty = store_create();
    assert(empty != NULL);
    assert(store_insert(empty, NULL) == -1);
    store_destroy(empty);
    test_ordered(0);
    test_ordered(1);
    test_zigzag();
    puts("PASS: record store ordering, ownership, balance, and cleanup");
    return 0;
}
