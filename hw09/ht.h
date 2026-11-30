/* Count occurrences of nonnegative integer keys using separate chaining.
 * The table owns its buckets and nodes; callers own only the ht_t pointer.
 */
#ifndef HT_H
#define HT_H

#include <stddef.h>

/* Opaque hash table type. */
typedef struct ht ht_t;

/* Create an empty table with a fixed number of nbuckets buckets (no resizing).
 * Return NULL if nbuckets is zero or allocation fails.
 */
ht_t *ht_create(size_t nbuckets);

/* Free all table memory. NULL does nothing. */
void ht_destroy(ht_t *t);

/* Add a nonnegative key or increment its count without adding another node.
 * Return 0 on success or -1 on failure.
 * The table remains unchanged on failure.
 * Assumes occurrence and distinct-key counts fit in size_t.
 */
int ht_add(ht_t *t, int key);

/* Return the occurrence count of a nonnegative key.
 * Return 0 if the key is absent or t is NULL.
 * Only the bucket selected by key % nbuckets is searched.
 */
size_t ht_count(const ht_t *t, int key);

/* Return the number of distinct keys, or 0 for NULL. */
size_t ht_size(const ht_t *t);

/* Return the longest chain length, or 0 if empty or NULL. */
size_t ht_longest_chain(const ht_t *t);

#endif
