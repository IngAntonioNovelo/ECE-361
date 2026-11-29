/* State statistics: exactly three buckets, collision chains, and one update per tick. */
#include "aux.h"
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

/* Four states and three buckets intentionally cause OFF/LOCKOUT collisions. */
enum { BUCKET_COUNT = 3 };
struct entry_node {
    aux_entry_t entry;
    struct entry_node *next;
};
struct aux {
    struct entry_node *buckets[BUCKET_COUNT];
};

/* Reject negative enum values as well as the state-count sentinel. */
static int valid_state(fsm_state_t state)
{
    return (unsigned)state < (unsigned)FSM_STATE_COUNT;
}

/* Apply only to validated states; the mapping is documented in SPEC.md. */
static size_t bucket_index(fsm_state_t state)
{
    return (unsigned)state % BUCKET_COUNT;
}

/* Traverse the collision chain without altering any links. */
static struct entry_node *find_node(const aux_t *table, fsm_state_t state)
{
    struct entry_node *node = table->buckets[bucket_index(state)];
    while (node != NULL && node->entry.state != state) {
        node = node->next;
    }
    return node;
}

/* Initialize each bucket explicitly to an empty chain. */
aux_t *aux_create(void)
{
    aux_t *table = malloc(sizeof *table);
    if (table != NULL) {
        for (size_t i = 0; i < BUCKET_COUNT; i++) {
            table->buckets[i] = NULL;
        }
    }
    return table;
}

/* Initialize both extrema from the first reading, even if it is negative. */
static int add_entry(aux_t *table, fsm_state_t state, float temp_c)
{
    struct entry_node *node = malloc(sizeof *node);
    if (node == NULL) {
        return -1;
    }
    size_t index = bucket_index(state);
    node->entry = (aux_entry_t){state, 1, temp_c, temp_c};
    node->next = table->buckets[index];
    table->buckets[index] = node;
    return 0;
}

/* Check overflow before modifying an existing entry. */
int aux_update(aux_t *table, fsm_state_t state, float temp_c)
{
    if (table == NULL || !valid_state(state) || !isfinite(temp_c)) {
        return -1;
    }
    struct entry_node *node = find_node(table, state);
    if (node == NULL) {
        return add_entry(table, state, temp_c);
    }
    if (node->entry.ticks == SIZE_MAX) {
        return -1;
    }
    node->entry.ticks++;
    if (temp_c < node->entry.min_temp_c) {
        node->entry.min_temp_c = temp_c;
    }
    if (temp_c > node->entry.max_temp_c) {
        node->entry.max_temp_c = temp_c;
    }
    return 0;
}

/* Missing entries stay absent until their first successful update. */
const aux_entry_t *aux_lookup(const aux_t *table, fsm_state_t state)
{
    if (table == NULL || !valid_state(state)) {
        return NULL;
    }
    const struct entry_node *node = find_node(table, state);
    return node == NULL ? NULL : &node->entry;
}

/* Walk every bucket and every node, including colliding states. */
void aux_visit(const aux_t *table, aux_visit_fn visit, void *context)
{
    if (table == NULL || visit == NULL) {
        return;
    }
    for (size_t i = 0; i < BUCKET_COUNT; i++) {
        for (const struct entry_node *node = table->buckets[i];
             node != NULL; node = node->next) {
            visit(&node->entry, context);
        }
    }
}

/* Save the next link before freeing each node in a chain. */
void aux_destroy(aux_t *table)
{
    if (table == NULL) {
        return;
    }
    for (size_t i = 0; i < BUCKET_COUNT; i++) {
        struct entry_node *node = table->buckets[i];
        while (node != NULL) {
            struct entry_node *next = node->next;
            free(node);
            node = next;
        }
    }
    free(table);
}
