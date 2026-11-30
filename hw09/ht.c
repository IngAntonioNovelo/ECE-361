/* Fixed-bucket occurrence table: colliding keys share a linked-list chain. */
#include "ht.h"
#include <stdlib.h>

/* One node per distinct key, regardless of how often that key is added. */
struct node
{
	int key;           /* Nonnegative integer supplied by the caller. */
	size_t count;      /* Number of successful additions of this key. */
	struct node *next; /* Next distinct key hashing to the same bucket. */
};

/* Keep representation private so callers cannot alter chain ownership. */
struct ht
{
	size_t nbuckets;        /* Fixed divisor for selecting a bucket. */
	size_t size;            /* Distinct keys, not total occurrences. */
	struct node **buckets; /* Allocated array of chain-head pointers. */
};

/* Allocate the table and its initially empty bucket array. */
ht_t *ht_create(size_t nbuckets)
{
	/* Zero buckets would make the modulo operation invalid. */
	if (nbuckets == 0)
	{
		return NULL;
	}

	ht_t *t = malloc(sizeof(*t));

	if (t == NULL)
	{
		return NULL;
	}

	/* calloc clears the bucket array for the initially empty chains. */
	t->buckets = calloc(nbuckets, sizeof(*t->buckets));

	if (t->buckets == NULL)
	{
		/* Roll back the first allocation if the second one fails. */
		free(t);
		return NULL;
	}

	t->nbuckets = nbuckets;
	t->size = 0;

	return t;
}

/* Search before allocating: repeated keys update their existing count only. */
int ht_add(ht_t *t, int key)
{
	if (t == NULL)
	{
		return -1;
	}

	/* The API requires nonnegative keys; equal remainders share this chain. */
	size_t index = key % t->nbuckets;

	struct node *current = t->buckets[index];

	while (current != NULL)
	{
		if (current->key == key)
		{
			/* Updating a duplicate leaves distinct size and chain length unchanged. */
			current->count++;
			return 0;
		}

		current = current->next;
	}

	/* No match: allocate before changing links so allocation failure is harmless. */
	struct node *new_node = malloc(sizeof(*new_node));

	if (new_node == NULL)
	{
		return -1;
	}

	new_node->key = key;
	new_node->count = 1;
	/* Prepend the new key while preserving all previous collisions. */
	new_node->next = t->buckets[index];

	t->buckets[index] = new_node;
	t->size++;

	return 0;
}

/* Read a key's frequency without modifying its node or the collision chain. */
size_t ht_count(const ht_t *t, int key)
{
	if (t == NULL)
	{
		return 0;
	}

	size_t index = key % t->nbuckets;

	const struct node *current = t->buckets[index];

	while (current != NULL)
	{
		if (current->key == key)
		{
			return current->count;
		}

		current = current->next;
	}

	/* Reaching the end of the selected chain means the key was never added. */
	return 0;
}

/* The cached distinct-key count makes this query constant time. */
size_t ht_size(const ht_t *t)
{
	if (t == NULL)
	{
		return 0;
	}

	return t->size;
}

/* Scan all buckets to measure the largest number of colliding distinct keys. */
size_t ht_longest_chain(const ht_t *t)
{
	if (t == NULL)
	{
		return 0;
	}

	size_t longest = 0;

	for (size_t i = 0; i < t->nbuckets; i++)
	{
		/* Reset the count for each bucket, including empty ones. */
		size_t length = 0;

		const struct node *current = t->buckets[i];

		while (current != NULL)
		{
			length++;
			current = current->next;
		}

		/* Keep the maximum seen so far rather than the current bucket's length. */
		if (length > longest)
		{
			longest = length;
		}
	}

	return longest;
}

/* Free each chain, then the bucket array, then the enclosing table. */
void ht_destroy(ht_t *t)
{
	if (t == NULL)
	{
		return;
	}

	for (size_t i = 0; i < t->nbuckets; i++)
	{
		struct node *current = t->buckets[i];

		while (current != NULL)
		{
			/* Save the link before freeing; current must not be read afterward. */
			struct node *next = current->next;

			free(current);

			current = next;
		}
	}

	free(t->buckets);
	free(t);
}
