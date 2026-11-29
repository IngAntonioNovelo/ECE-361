/* Public statistics interface; callers never see bucket or chain pointers. */
#ifndef AUX_H
#define AUX_H

#include "fsm.h"
#include <stddef.h>

/* Statistics accumulated once per one-second thermostat tick. */
typedef struct {
    fsm_state_t state;
    size_t ticks;
    float min_temp_c;
    float max_temp_c;
} aux_entry_t;

/* Opaque hash table with exactly three separately chained buckets. */
typedef struct aux aux_t;
typedef void (*aux_visit_fn)(const aux_entry_t *entry, void *context);

/* Allocate an empty table; NULL means allocation failed. */
aux_t *aux_create(void);
/* Record one tick: create the state entry or update its count and extrema.
   Return 0 on success; -1 for NULL, invalid state, nonfinite temperature,
   allocation failure, or count overflow. Errors leave statistics unchanged. */
int aux_update(aux_t *table, fsm_state_t state, float temp_c);
/* Return a table-owned entry or NULL for an absent state/invalid input.
   Entry addresses remain valid until destruction; values change on update. */
const aux_entry_t *aux_lookup(const aux_t *table, fsm_state_t state);
/* Visit each entry once in unspecified order. NULL table/callback is a no-op.
   The callback must not update or destroy the table. Context may be NULL. */
void aux_visit(const aux_t *table, aux_visit_fn visit, void *context);
/* Free every chain and the table; NULL is allowed. */
void aux_destroy(aux_t *table);

#endif
