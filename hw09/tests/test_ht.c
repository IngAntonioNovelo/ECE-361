/* Check public behavior without depending on the table's private node layout. */
#include "ht.h"
#include <stdio.h>
#include <stdlib.h>

/* Print each named result and accumulate a summary for the process exit code. */
static void check(int condition, const char *name,
		size_t *passed, size_t *failed)
{
	if (condition)
	{
		printf("PASS: %s\n", name);
		(*passed)++;
	}
	else
	{
		printf("FAIL: %s\n", name);
		(*failed)++;
	}
}

/* Build a table and check every inserted key,
 * size, and longest chain.
 */
static int test_sequence(size_t nbuckets, int step,
		size_t expected_chain)
{
	ht_t *t = ht_create(nbuckets);

	if (t == NULL)
	{
		return 0;
	}

	int ok = 1;

	/* step controls how keys distribute under the chosen bucket divisor. */
	for (int i = 1; i <= 1000; i++)
	{
		if (ht_add(t, i * step) != 0)
		{
			ok = 0;
			break;
		}
	}

	if (ok)
	{
		/* All generated keys are distinct; collisions must not lose any counts. */
		ok = ht_size(t) == 1000 &&
			ht_longest_chain(t) == expected_chain;

		for (int i = 1; i <= 1000; i++)
		{
			if (ht_count(t, i * step) != 1)
			{
				ok = 0;
			}
		}
	}

	ht_destroy(t);

	return ok;
}

/* Run invalid-pointer, frequency, collision, and bucket-distribution checks. */
int main(void)
{
	size_t passed = 0;
	size_t failed = 0;

	/* Test zero buckets. */
	ht_t *t = ht_create(0);

	check(t == NULL,
		"zero buckets rejected", &passed, &failed);

	ht_destroy(t);

	/* Test NULL arguments. */
	check(ht_add(NULL, 5) == -1,
		"NULL add rejected", &passed, &failed);

	check(ht_count(NULL, 5) == 0,
		"NULL count is zero", &passed, &failed);

	check(ht_size(NULL) == 0,
		"NULL size is zero", &passed, &failed);

	check(ht_longest_chain(NULL) == 0,
		"NULL longest chain is zero", &passed, &failed);

	ht_destroy(NULL);

	check(1,
		"NULL destroy returns normally", &passed, &failed);

	/* Create a table with 10 buckets. */
	t = ht_create(10);

	if (t == NULL)
	{
		check(0, "create 10 buckets", &passed, &failed);
		return EXIT_FAILURE;
	}

	/* Test an empty table. */
	check(ht_size(t) == 0 &&
		ht_count(t, 5) == 0 &&
		ht_longest_chain(t) == 0,
		"empty table", &passed, &failed);

	/* Test duplicate keys. */
	check(ht_add(t, 5) == 0 &&
		ht_add(t, 5) == 0 &&
		ht_add(t, 5) == 0 &&
		ht_count(t, 5) == 3 &&
		ht_size(t) == 1 &&
		ht_longest_chain(t) == 1,
		"one key added three times", &passed, &failed);

	/* Both 5 and 15 hash to bucket 5 with ten buckets; counts stay independent. */
	check(ht_add(t, 15) == 0 &&
		ht_count(t, 5) == 3 &&
		ht_count(t, 15) == 1 &&
		ht_size(t) == 2 &&
		ht_longest_chain(t) == 2,
		"collision: keys 5 and 15", &passed, &failed);

	/* Test missing keys. */
	check(ht_count(t, 25) == 0,
		"missing key in occupied bucket", &passed, &failed);

	check(ht_count(t, 7) == 0,
		"missing key in empty bucket", &passed, &failed);

	/* Test key zero. */
	check(ht_add(t, 0) == 0 &&
		ht_count(t, 0) == 1 &&
		ht_size(t) == 3 &&
		ht_longest_chain(t) == 2,
		"key zero", &passed, &failed);

	ht_destroy(t);

	/* Keys 1..1000 occupy ten buckets evenly: 100 nodes per chain. */
	check(test_sequence(10, 1, 100),
		"Table 2 row 1: longest chain 100",
		&passed, &failed);

	/* With 1000 buckets, those keys each occupy a different bucket. */
	check(test_sequence(1000, 1, 1),
		"Table 2 row 2: longest chain 1",
		&passed, &failed);

	/* Multiples of ten use only 100 of the 1000 buckets: ten nodes per chain. */
	check(test_sequence(1000, 10, 10),
		"Table 2 row 3: longest chain 10",
		&passed, &failed);

	/* 10 and 1009 are coprime, so these 1000 remainders are all different. */
	check(test_sequence(1009, 10, 1),
		"Table 2 row 4: longest chain 1",
		&passed, &failed);

	/* Worst-case collision test. */
	check(test_sequence(1, 1, 1000),
		"one bucket: longest chain 1000",
		&passed, &failed);

	/* Display final results. */
	printf("\n%zu passed, %zu failed\n", passed, failed);

	/* Let make and shell scripts detect failure without parsing printed text. */
	return failed == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
