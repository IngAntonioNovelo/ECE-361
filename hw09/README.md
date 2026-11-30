# ECE 361 - Homework 9

## Overview

This program implements a hash table using separate chaining.
Each bucket contains a singly linked list of distinct keys.
When a duplicate key is added, its occurrence count is
incremented instead of allocating another node.

The hash table uses the modulo operator to determine which
bucket a key belongs to.

## Build and Test

Compile the program:

```bash
make
```

Run the functional tests:

```bash
make test
```

Run memory and undefined behavior checks:

```bash
make memcheck
```

Remove compiled files:

```bash
make clean
```

## Table 2 Results

| Keys | Buckets | Longest Chain |
|---|---:|---:|
| 1, 2, ..., 1000 | 10 | 100 |
| 1, 2, ..., 1000 | 1000 | 1 |
| 10, 20, ..., 10000 | 1000 | 10 |
| 10, 20, ..., 10000 | 1009 | 1 |

Row 3 produces a longest chain of 10 because the keys and
the bucket count share a common factor of 10, resulting
in only 100 of the 1000 buckets being used.

Using 1009 buckets fixes this problem because 1009 and 10
are relatively prime, allowing all 1000 keys to map to
different buckets.

## Test Results

- Functional tests: 17 passed, 0 failed.
- Sanitizer tests: 17 passed, 0 failed.
- No memory leaks or undefined behavior were reported
  during testing.
# Homework 09: Integer occurrence hash table

The table counts occurrences of nonnegative integer keys. It uses a fixed
number of buckets and separate chaining: distinct keys with the same remainder
share a linked list. Adding an existing key increments its count without adding
another node or increasing the distinct-key size.

## Build and test

From `hw09/`:

```sh
make
make test
make memcheck
make clean
```

The Makefile uses GCC with `-std=c11 -Wall -Wextra -Werror`. `make test` runs
the normal test program. `make memcheck` builds a separate executable with
AddressSanitizer and UndefinedBehaviorSanitizer, enables leak detection, and
stops on sanitizer errors. `make clean` removes the generated objects and binaries.

## Files and interface

| File | Purpose |
|---|---|
| `ht.h` | Public interface and opaque `ht_t` declaration. |
| `ht.c` | Private table, bucket array, collision nodes, and operations. |
| `tests/test_ht.c` | Named checks for counts, collisions, distribution, and NULL handling. |
| `pseudocode` | Step-by-step descriptions of the data and algorithms. |
| `AI_USAGE.md` | Record of assistance used for this comment/documentation update. |

`ht_create(n)` allocates a table; zero buckets or allocation failure returns
NULL. `ht_add` adds a key or increments its count. `ht_count` reads a key's
frequency, `ht_size` reads the number of distinct keys, and `ht_longest_chain`
measures the largest number of distinct keys sharing a bucket. `ht_destroy`
frees every node, the bucket array, and the table.

Key-taking operations assume nonnegative keys; counts are assumed to fit in
`size_t`. There is no resizing. A NULL table is rejected by `ht_add`, treated
as empty by queries, and accepted by destruction.

## Why the chain-length tests have these results

Each sequence inserts 1,000 distinct keys, then checks every key's count.

| Buckets | Keys | Expected longest chain |
|---:|---|---:|
| 10 | 1 through 1,000 | 100 |
| 1,000 | 1 through 1,000 | 1 |
| 1,000 | 10, 20, ..., 10,000 | 10 |
| 1,009 | 10, 20, ..., 10,000 | 1 |
| 1 | 1 through 1,000 | 1,000 |

Multiples of ten use only 100 buckets when the divisor is 1,000. With divisor
1,009, multiplication by ten gives distinct remainders for these 1,000 keys
because ten and 1,009 are coprime.
