/* Timestamp-keyed AVL tree owning record copies and cached subtree heights. */
#include "store.h"
#include <stdlib.h>

/* Nodes own record copies; cached heights allow local AVL rebalancing. */
struct node {
    record_t record;
    struct node *left;
    struct node *right;
    size_t height;
};
struct store {
    struct node *root;
    size_t count;
};

/* Compare directly rather than subtracting potentially distant timestamps. */
int record_compare(const record_t *a, const record_t *b)
{
    time_t x = a->reading.timestamp;
    time_t y = b->reading.timestamp;
    return (x > y) - (x < y);
}

/* Missing children contribute zero to their parent's height. */
static size_t node_height(const struct node *node)
{
    return node == NULL ? 0 : node->height;
}

/* Refresh after changing either child link. */
static void update_height(struct node *node)
{
    size_t left = node_height(node->left);
    size_t right = node_height(node->right);
    node->height = 1 + (left > right ? left : right);
}

/* Promote the left child while preserving in-order record ordering. */
static struct node *rotate_right(struct node *root)
{
    struct node *next = root->left;
    root->left = next->right;
    next->right = root;
    update_height(root);
    update_height(next);
    return next;
}

/* Promote the right child; update the demoted node before its new parent. */
static struct node *rotate_left(struct node *root)
{
    struct node *next = root->right;
    root->right = next->left;
    next->left = root;
    update_height(root);
    update_height(next);
    return next;
}

/* Restore the AVL height difference of at most one after insertion. */
static struct node *rebalance(struct node *root)
{
    update_height(root);
    size_t left = node_height(root->left);
    size_t right = node_height(root->right);
    if (left > right && left - right > 1) {
        if (node_height(root->left->right) > node_height(root->left->left)) {
            root->left = rotate_left(root->left);
        }
        return rotate_right(root);
    }
    if (right > left && right - left > 1) {
        if (node_height(root->right->left) > node_height(root->right->right)) {
            root->right = rotate_right(root->right);
        }
        return rotate_left(root);
    }
    return root;
}

/* Allocate only at the insertion point; propagate errors without changing links. */
static struct node *insert_node(struct node *root, const record_t *record,
                                int *result)
{
    if (root == NULL) {
        struct node *node = malloc(sizeof *node);
        if (node == NULL) {
            *result = -1;
            return NULL;
        }
        *node = (struct node){*record, NULL, NULL, 1};
        *result = 0;
        return node;
    }
    int order = record_compare(record, &root->record);
    if (order == 0) {
        *result = 1;
        return root;
    }
    struct node **child = order < 0 ? &root->left : &root->right;
    struct node *next = insert_node(*child, record, result);
    if (*result != 0) {
        return root;
    }
    *child = next;
    return rebalance(root);
}

/* Initialize explicit fields without assuming a particular NULL representation. */
store_t *store_create(void)
{
    store_t *store = malloc(sizeof *store);
    if (store != NULL) {
        store->root = NULL;
        store->count = 0;
    }
    return store;
}

/* Count a record only when a new timestamp was successfully inserted. */
int store_insert(store_t *store, const record_t *record)
{
    if (store == NULL || record == NULL || store->count == SIZE_MAX) {
        return -1;
    }
    int result;
    store->root = insert_node(store->root, record, &result);
    if (result == 0) {
        store->count++;
    }
    return result;
}

/* Search one branch per comparison; rotations never relocate record allocations. */
const record_t *store_find(const store_t *store, time_t timestamp)
{
    const struct node *node = store == NULL ? NULL : store->root;
    record_t key = {.reading = {.timestamp = timestamp}};
    while (node != NULL) {
        int order = record_compare(&key, &node->record);
        if (order == 0) {
            return &node->record;
        }
        node = order < 0 ? node->left : node->right;
    }
    return NULL;
}

/* In-order traversal visits timestamps from earliest to latest. */
static void visit_nodes(const struct node *node, store_visit_fn visit, void *context)
{
    if (node == NULL) {
        return;
    }
    visit_nodes(node->left, visit, context);
    visit(&node->record, context);
    visit_nodes(node->right, visit, context);
}

/* Ignore absent stores or callbacks; context may legitimately be NULL. */
void store_visit(const store_t *store, store_visit_fn visit, void *context)
{
    if (store != NULL && visit != NULL) {
        visit_nodes(store->root, visit, context);
    }
}

/* Constant-time metadata queries also handle absent stores. */
size_t store_count(const store_t *store)
{
    return store == NULL ? 0 : store->count;
}

/* Cached heights avoid walking the entire tree for this query. */
size_t store_height(const store_t *store)
{
    return store == NULL ? 0 : node_height(store->root);
}

/* Postorder cleanup releases children before their owning parent. */
static void destroy_nodes(struct node *node)
{
    if (node != NULL) {
        destroy_nodes(node->left);
        destroy_nodes(node->right);
        free(node);
    }
}

/* AVL balance bounds recursion depth even for increasing timestamp input. */
void store_destroy(store_t *store)
{
    if (store != NULL) {
        destroy_nodes(store->root);
        free(store);
    }
}
