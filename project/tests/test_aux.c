/* Verify state statistics, collision-chain lookup, traversal, and destruction. */
#include "aux.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

/* Accumulate visits without assuming bucket or chain order. */
struct totals {
    unsigned seen;
    size_t ticks;
};

/* Each state must appear once even when two states share a bucket. */
static void collect(const aux_entry_t *entry, void *context)
{
    struct totals *totals = context;
    unsigned bit = 1u << entry->state;
    assert((totals->seen & bit) == 0);
    totals->seen |= bit;
    totals->ticks += entry->ticks;
}

/* Reject invalid updates without creating or modifying entries. */
static void test_invalid(aux_t *table)
{
    assert(aux_update(NULL, FSM_OFF, 20.0f) == -1);
    assert(aux_update(table, (fsm_state_t)-1, 20.0f) == -1);
    assert(aux_update(table, FSM_STATE_COUNT, 20.0f) == -1);
    assert(aux_update(table, FSM_HEATING, NAN) == -1);
    assert(aux_update(table, FSM_HEATING, INFINITY) == -1);
    assert(aux_lookup(table, FSM_HEATING) == NULL);
    assert(aux_lookup(NULL, FSM_OFF) == NULL);
    assert(aux_lookup(table, (fsm_state_t)-1) == NULL);
    assert(aux_lookup(table, FSM_STATE_COUNT) == NULL);
}

/* Exercise missing entries, collisions, repeated updates, visits, and cleanup. */
int main(void)
{
    aux_t *table = aux_create();
    assert(table != NULL);
    assert(aux_lookup(table, FSM_OFF) == NULL);
    struct totals totals = {0, 0};
    aux_visit(table, collect, &totals);
    assert(totals.seen == 0 && totals.ticks == 0);
    test_invalid(table);

    /* LOCKOUT is inserted at the head of OFF's bucket; both must remain usable. */
    assert(aux_update(table, FSM_OFF, -5.0f) == 0);
    const aux_entry_t *off = aux_lookup(table, FSM_OFF);
    assert(off != NULL && off->ticks == 1);
    assert(off->min_temp_c == -5.0f && off->max_temp_c == -5.0f);
    assert(aux_update(table, FSM_LOCKOUT, 24.0f) == 0);
    assert(aux_update(table, FSM_OFF, -10.0f) == 0);
    assert(aux_update(table, FSM_OFF, 10.0f) == 0);
    assert(aux_update(table, FSM_OFF, 0.0f) == 0);
    assert(aux_lookup(table, FSM_OFF) == off);
    assert(off->ticks == 4 && off->min_temp_c == -10.0f && off->max_temp_c == 10.0f);
    assert(aux_lookup(table, FSM_LOCKOUT)->ticks == 1);
    assert(aux_update(table, FSM_OFF, -INFINITY) == -1);
    assert(off->ticks == 4 && off->min_temp_c == -10.0f);

    /* Populate the other buckets and verify total ticks across all four states. */
    assert(aux_update(table, FSM_HEATING, 19.0f) == 0);
    assert(aux_update(table, FSM_COOLING, 25.0f) == 0);
    assert(aux_update(table, FSM_LOCKOUT, 23.0f) == 0);
    assert(aux_lookup(table, FSM_LOCKOUT)->min_temp_c == 23.0f);
    assert(aux_lookup(table, FSM_LOCKOUT)->max_temp_c == 24.0f);
    aux_visit(table, collect, &totals);
    assert(totals.seen == 15u && totals.ticks == 8);
    aux_visit(NULL, collect, NULL);
    aux_visit(table, NULL, NULL);
    aux_destroy(table);

    /* Destruction must also tolerate empty tables and NULL pointers. */
    table = aux_create();
    assert(table != NULL);
    aux_destroy(table);
    aux_destroy(NULL);
    puts("PASS: state statistics, collisions, updates, and cleanup");
    return 0;
}
