/* Public record store: immutable lookup views over privately owned tree nodes. */
#ifndef STORE_H
#define STORE_H

#include "sensor.h"
#include "fsm.h"
#include <stddef.h>
#include <stdint.h>

/* One tick, keyed solely by reading.timestamp. */
typedef struct {
    reading_t reading;
    fsm_state_t state;
    uint32_t status;
} record_t;

/* Private AVL-balanced binary search tree. */
typedef struct store store_t;
typedef void (*store_visit_fn)(const record_t *record, void *context);

/* Compare non-NULL records by timestamp: return -1, 0, or 1. */
int record_compare(const record_t *a, const record_t *b);
/* Allocate an empty store; return NULL on allocation failure. */
store_t *store_create(void);
/* Copy a record into the store: 0 success, -1 invalid input/allocation failure,
   1 duplicate timestamp. Failure leaves existing records unchanged. */
int store_insert(store_t *store, const record_t *record);
/* Return a store-owned record or NULL if absent/invalid. The pointer remains
   valid until destruction; callers must not free or modify it. */
const record_t *store_find(const store_t *store, time_t timestamp);
/* Visit records in increasing timestamp order. NULL store/callback is a no-op.
   The callback must not insert into or destroy the store during traversal. */
void store_visit(const store_t *store, store_visit_fn visit, void *context);
/* NULL stores have count and height zero; a single-node tree has height one. */
size_t store_count(const store_t *store);
size_t store_height(const store_t *store);
/* Free all records/nodes and the store itself; NULL is allowed. */
void store_destroy(store_t *store);

#endif
