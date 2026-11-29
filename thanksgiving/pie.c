/*
 * ECE 361 Thanksgiving contest — experimental hybrid.
 * Derived from the supplied OpenAI small-k list and Neon large-k tree.
 * SMALL_K is an experimental tuning parameter, not a proven optimum.
 * Buffered input/output, one allocation per guest, no global guest array.
 * Large-k mode uses GCC builtins and a tunable FIFO traversal bitmask.
 * Paired construction: leaves store only metadata and name; internal
 * nodes link pairs during reading, then become balanced tree nodes.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_GUESTS 1000000U
#define MAX_NAME_CHARS 40U
#define MAX_NAME_BYTES (4U * MAX_NAME_CHARS)
#define MAX_K 2000000000U

#ifndef SMALL_K
#define SMALL_K 8U
#endif

#ifndef WALK_RING
#define WALK_RING 64U
#endif

#if WALK_RING < 1 || WALK_RING > 64 || (WALK_RING & (WALK_RING - 1)) != 0
#error "WALK_RING must be a power of two from 1 to 64"
#endif

#if WALK_RING <= 32
typedef uint32_t walk_mask_t;
#define MASK_ONE UINT32_C(1)
#define MASK_CTZ __builtin_ctz
#else
typedef uint64_t walk_mask_t;
#define MASK_ONE UINT64_C(1)
#define MASK_CTZ __builtin_ctzll
#endif

/* Tuned I/O defaults. */
#ifndef IN_BUF
#define IN_BUF 65536U
#endif
#ifndef OUT_BUF
#define OUT_BUF 32768U
#endif

/* Maximum UTF-8 name bytes, optional CR, and newline. */
#if IN_BUF < (MAX_NAME_BYTES + 2U)
#error "IN_BUF too small for the maximum guest name"
#endif
/* Longest output prefix (12 bytes), name, and newline. */
#if OUT_BUF < (MAX_NAME_BYTES + 13U)
#error "OUT_BUF too small for the maximum output line"
#endif

#define DEAD_BIT 0x80000000U
#define CNT_MASK 0x000FFFFFU
#define LEAF_BIT 0x40000000U
#define LEN_SHIFT 20U
#define LEN_MASK 0xFFU

/* Common metadata; internal nodes store two pointers in payload.
 * Leaf nodes never need a temporary list pointer. memcpy permits
 * unaligned pointer storage without violating aliasing rules. */
typedef struct guest {
	uint32_t cnt;
	char payload[];
} guest_t;

static inline guest_t *child(const guest_t *g, unsigned side)
{
	guest_t *r;
	memcpy(&r, g->payload + side * sizeof r, sizeof r);
	return r;
}

static inline void set_child(guest_t *g, unsigned side, guest_t *r)
{
	memcpy(g->payload + side * sizeof r, &r, sizeof r);
}

typedef struct small_guest {
	struct small_guest *next;
	uint8_t len;
	char name[];
} small_guest_t;

typedef struct {
	size_t used;
	char buf[OUT_BUF];
} out_t;

static inline void out_flush(out_t *o)
{
	if (o->used > 0U)
	{
		fwrite(o->buf, 1, o->used, stdout);
		o->used = 0U;
	}
}

static inline void out_line(out_t *o, const char *prefix, size_t plen, const guest_t *g)
{
	uint32_t raw = g->cnt;
	size_t len = (raw >> LEN_SHIFT) & LEN_MASK;
	const char *name = g->payload + ((raw & LEAF_BIT) ? 0U : 2U * sizeof(guest_t *));
	if (__builtin_expect(o->used + plen + len + 1U > OUT_BUF, 0))
	{
		out_flush(o);
	}
	memcpy(o->buf + o->used, prefix, plen);
	o->used += plen;
	memcpy(o->buf + o->used, name, len);
	o->used += len;
	o->buf[o->used++] = '\n';
}

/* While reading, every internal node links its preceding leaf and
 * the next internal node. An unmatched final leaf is kept separately. */
static void free_pairs(guest_t *head, guest_t *pending)
{
	while (head != NULL)
	{
		guest_t *next = child(head, 1U);
		free(child(head, 0U));
		free(head);
		head = next;
	}
	free(pending);
}

static void free_tree(guest_t *n)
{
	while (n != NULL)
	{
		if (n->cnt & LEAF_BIT)
		{
			free(n);
			return;
		}
		guest_t *r = child(n, 1U);
		free_tree(child(n, 0U));
		free(n);
		n = r;
	}
}

/* An odd-position leaf is taken from the next pair without advancing
 * the pair cursor. Its following even-position internal node advances
 * that cursor. The final unpaired leaf is used when the cursor is NULL. */
static guest_t *build_walk(guest_t **next, guest_t *last, uint32_t count)
{
	if (count == 0U) return NULL;
	if (count == 1U) return *next ? child(*next, 0U) : last;
	uint32_t lc = (count >> 1U) | 1U;
	guest_t *left = build_walk(next, last, lc);
	guest_t *root = *next;
	*next = child(root, 1U);
	set_child(root, 0U, left);
	root->cnt |= lc;
	set_child(root, 1U, build_walk(next, last, count - lc - 1U));
	return root;
}

typedef struct {
	guest_t *at;
	uint32_t rank;
} walk_t;

/*
 * Advance one walk by one level. Returns 1 if the guest was found and marked
 * dead, or 0 if the walk moved to a child (prefetched with write intent).
 */
static inline uint32_t step_walk(walk_t *w)
{
	guest_t *node = w->at;
	uint32_t raw = node->cnt;
	uint32_t l = raw & CNT_MASK;
	uint32_t dead = raw >> 31U;
	uint32_t rank = w->rank;

	if (__builtin_expect(rank == l && !dead, 0))
	{
		node->cnt = raw | DEAD_BIT;
		return 1U;
	}

	uint32_t go_left = (rank < l);
	node->cnt = raw - go_left;
	w->rank = rank - ((l + 1U - dead) & (go_left - 1U));

	guest_t *next = child(node, 1U - go_left);
	w->at = next;
	__builtin_prefetch(next, 1, 0);
	return 0U;
}

static inline int name_valid_utf8(const unsigned char *s, size_t len)
{
	if (__builtin_expect(len <= MAX_NAME_CHARS, 1))
	{
		return 1;
	}
	if (len > MAX_NAME_BYTES)
	{
		return 0;
	}
	size_t chars = 0U;
	for (size_t i = 0U; i < len; i++)
	{
		chars += ((s[i] & 0xC0U) != 0x80U);
	}
	return chars <= MAX_NAME_CHARS;
}

static inline int add_guest(guest_t **head, guest_t **tail, guest_t **pending, uint32_t *count,
			    const unsigned char *s, size_t len)
{
	if (len > 0U && s[len - 1U] == '\r')
	{
		len--;
	}
	if (len == 0U)
	{
		return 0;
	}
	if (__builtin_expect(*count >= MAX_GUESTS || !name_valid_utf8(s, len), 0))
	{
		fprintf(stderr, "invalid guest name or too many guests\n");
		return -1;
	}

	uint32_t leaf = ((*count & 1U) == 0U);
	size_t offset = leaf ? 0U : 2U * sizeof(guest_t *);
	size_t bytes = offsetof(guest_t, payload) + offset + len;
	if (bytes < sizeof(guest_t)) bytes = sizeof(guest_t);
	guest_t *node = malloc(bytes);
	if (__builtin_expect(node == NULL, 0))
	{
		fprintf(stderr, "out of memory\n");
		return -1;
	}

	node->cnt = ((uint32_t)len << LEN_SHIFT) | (leaf ? LEAF_BIT : 0U);
	memcpy(node->payload + offset, s, len);
	if (leaf)
	{
		*pending = node;
	}
	else
	{
		set_child(node, 0U, *pending);
		set_child(node, 1U, NULL);
		*pending = NULL;
		if (*tail == NULL) *head = node;
		else set_child(*tail, 1U, node);
		*tail = node;
	}
	(*count)++;
	return 0;
}

static int read_guests(guest_t **head_out, guest_t **last_out, uint32_t *count_out)
{
	unsigned char buf[IN_BUF];
	size_t start = 0U;
	size_t end = 0U;
	int eof = 0;
	guest_t *head = NULL;
	guest_t *tail = NULL;
	guest_t *pending = NULL;
	uint32_t count = 0U;

	for (;;)
	{
		unsigned char *nl = memchr(buf + start, '\n', end - start);
		if (nl != NULL)
		{
			size_t stop = (size_t)(nl - buf);
			if (add_guest(&head, &tail, &pending, &count, buf + start, stop - start) != 0)
			{
				free_pairs(head, pending);
				return -1;
			}
			start = stop + 1U;
			continue;
		}
		if (eof)
		{
			if (add_guest(&head, &tail, &pending, &count, buf + start, end - start) != 0)
			{
				free_pairs(head, pending);
				return -1;
			}
			break;
		}
		if (start > 0U)
		{
			memmove(buf, buf + start, end - start);
			end -= start;
			start = 0U;
		}
		if (end == IN_BUF)
		{
			fprintf(stderr, "invalid guest name or too many guests\n");
			free_pairs(head, pending);
			return -1;
		}

		size_t got = fread(buf + end, 1, IN_BUF - end, stdin);
		if (got == 0U)
		{
			if (ferror(stdin))
			{
				perror("stdin");
				free_pairs(head, pending);
				return -1;
			}
			eof = 1;
		}
		end += got;
	}

	*head_out = head;
	*last_out = pending;
	*count_out = count;
	return 0;
}

static int parse_k(int argc, char **argv, uint32_t *k_out)
{
	if (argc != 2 || argv[1][0] == '\0')
	{
		return -1;
	}
	uint64_t value = 0U;
	for (const unsigned char *p = (const unsigned char *)argv[1]; *p != '\0'; p++)
	{
		if (*p < '0' || *p > '9')
		{
			return -1;
		}
		value = value * 10U + (uint64_t)(*p - '0');
		if (value > MAX_K)
		{
			return -1;
		}
	}
	if (value == 0U)
	{
		return -1;
	}
	*k_out = (uint32_t)value;
	return 0;
}

static void free_small_list(small_guest_t *head)
{
	while (head != NULL)
	{
		small_guest_t *next = head->next;
		free(head);
		head = next;
	}
}

static int add_small(small_guest_t **head, small_guest_t **tail, uint32_t *count,
	const unsigned char *name, size_t length)
{
	if (length > 0U && name[length - 1U] == '\r')
	{
		length--;
	}
	if (length == 0U)
	{
		return 0;
	}
	if (!name_valid_utf8(name, length) || *count >= MAX_GUESTS)
	{
		fputs("invalid guest name or too many guests\n", stderr);
		return -1;
	}
	small_guest_t *g = malloc(offsetof(small_guest_t, name) + length);
	if (g == NULL)
	{
		perror("malloc");
		return -1;
	}
	g->next = NULL;
	g->len = (uint8_t)length;
	memcpy(g->name, name, length);
	if (*tail != NULL)
	{
		(*tail)->next = g;
	}
	else
	{
		*head = g;
	}
	*tail = g;
	++*count;
	return 0;
}

static int read_small(small_guest_t **head_out, small_guest_t **tail_out, uint32_t *count_out)
{
	unsigned char buf[IN_BUF];
	size_t start = 0U, end = 0U;
	int eof = 0;
	small_guest_t *head = NULL, *tail = NULL;
	uint32_t count = 0U;
	for (;;)
	{
		unsigned char *nl = memchr(buf + start, '\n', end - start);
		if (nl != NULL)
		{
			size_t stop = (size_t)(nl - buf);
			if (add_small(&head, &tail, &count, buf + start, stop - start) != 0)
			{
				free_small_list(head);
				return -1;
			}
			start = stop + 1U;
			continue;
		}
		if (eof)
		{
			if (add_small(&head, &tail, &count, buf + start, end - start) != 0)
			{
				free_small_list(head);
				return -1;
			}
			break;
		}
		if (start > 0U)
		{
			memmove(buf, buf + start, end - start);
			end -= start;
			start = 0U;
		}
		if (end == IN_BUF)
		{
			fputs("invalid guest name or too many guests\n", stderr);
			free_small_list(head);
			return -1;
		}
		size_t got = fread(buf + end, 1U, IN_BUF - end, stdin);
		if (got == 0U)
		{
			if (ferror(stdin))
			{
				perror("stdin");
				free_small_list(head);
				return -1;
			}
			eof = 1;
		}
		end += got;
	}
	*head_out = head;
	*tail_out = tail;
	*count_out = count;
	return 0;
}

static void emit_small(out_t *out, const char *prefix, size_t prefix_len,
	const small_guest_t *g)
{
	if (out->used + prefix_len + g->len + 1U > OUT_BUF)
	{
		out_flush(out);
	}
	memcpy(out->buf + out->used, prefix, prefix_len);
	out->used += prefix_len;
	memcpy(out->buf + out->used, g->name, g->len);
	out->used += g->len;
	out->buf[out->used++] = '\n';
}

static int run_small(uint32_t k)
{
	small_guest_t *head = NULL, *tail = NULL;
	uint32_t remaining = 0U;
	if (read_small(&head, &tail, &remaining) != 0)
	{
		return 1;
	}
	if (remaining == 0U)
	{
		puts("no guests: more pie for the cook");
		return 0;
	}
	out_t out = {0};
	tail->next = head;
	small_guest_t *prev = tail;
	while (remaining > 1U)
	{
		for (uint32_t j = 1U; j < k; j++)
		{
			prev = prev->next;
		}
		small_guest_t *removed = prev->next;
		prev->next = removed->next;
		emit_small(&out, "couch: ", 7U, removed);
		free(removed);
		remaining--;
	}
	small_guest_t *winner = prev->next;
	emit_small(&out, "last slice: ", 12U, winner);
	out_flush(&out);
	free(winner);
	return fflush(stdout) == 0 ? 0 : 1;
}

int main(int argc, char **argv)
{
	uint32_t k;
	if (parse_k(argc, argv, &k) != 0)
	{
		fprintf(stderr, "usage: ./pie k (k >= 1)\n");
		return 1;
	}

	if (k <= SMALL_K)
	{
		return run_small(k);
	}

	guest_t *head = NULL, *last = NULL;
	uint32_t remaining = 0U;
	if (read_guests(&head, &last, &remaining) != 0)
	{
		return 1;
	}

	if (remaining == 0U)
	{
		puts("no guests: more pie for the cook");
		return 0;
	}

	out_t out;
	out.used = 0U;
	uint32_t start = 0U;

	/* Large-k mode: pipelined root-to-leaf walks */
	guest_t *tree = build_walk(&head, last, remaining);
	enum { RING = WALK_RING, RING_MASK = WALK_RING - 1U };
	walk_t ring[RING];
	const uint32_t n = remaining;
	const uint32_t km = k - 1U;
	uint32_t issued = 0U;
	uint32_t emitted = 0U;
	walk_mask_t active_mask = 0U;

	while (emitted < n)
	{
		if (issued < n && issued - emitted < RING)
		{
			uint32_t chosen = 0U;
			if (remaining > 1U)
			{
				uint32_t offset = km >= remaining ? km % remaining : km;
				chosen = start + offset;
				if (chosen >= remaining)
				{
					chosen -= remaining;
				}
				remaining--;
				start = (chosen == remaining) ? 0U : chosen;
			}

			uint32_t slot = issued & RING_MASK;
			ring[slot].at = tree;
			ring[slot].rank = chosen;
			active_mask |= (MASK_ONE << slot);
			issued++;
		}

		/*
		 * Step active walks strictly in FIFO (oldest-to-newest) order
		 * by splitting the bitmask at the ring head.
		 */
		uint32_t head_slot = emitted & RING_MASK;
		walk_mask_t m_hi = active_mask & ((walk_mask_t)~(walk_mask_t)0 << head_slot);
		walk_mask_t m_lo = active_mask & ((MASK_ONE << head_slot) - MASK_ONE);

		while (m_hi)
		{
			uint32_t slot = (uint32_t)MASK_CTZ(m_hi);
			m_hi &= m_hi - 1U;
			if (step_walk(&ring[slot]))
			{
				active_mask &= ~(MASK_ONE << slot);
			}
		}
		while (m_lo)
		{
			uint32_t slot = (uint32_t)MASK_CTZ(m_lo);
			m_lo &= m_lo - 1U;
			if (step_walk(&ring[slot]))
			{
				active_mask &= ~(MASK_ONE << slot);
			}
		}

		/* Emit completed walks at the head of the ring in exact order. */
		while (emitted < issued && !(active_mask & (MASK_ONE << (emitted & RING_MASK))))
		{
			const guest_t *g = ring[emitted & RING_MASK].at;
			if (__builtin_expect(emitted + 1U < n, 1))
			{
				out_line(&out, "couch: ", 7U, g);
			}
			else
			{
				out_line(&out, "last slice: ", 12U, g);
			}
			emitted++;
		}
	}

	out_flush(&out);
	free_tree(tree);
	return fflush(stdout) == 0 ? 0 : 1;
}
