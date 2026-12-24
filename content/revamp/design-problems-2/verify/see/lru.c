#include <stdio.h>
#include <stdlib.h>

/* A node lives in two structures: the
   recency list (prev, next) and a hash
   chain (hnext). */
typedef struct Node {
    int key, val;
    struct Node *prev, *next, *hnext;
} Node;

typedef struct {
    int cap, size;
    unsigned M;              /* buckets */
    Node **bucket;
    Node head, tail;         /* sentinels */
} LRU;

void lru_init(LRU *c, int cap)
{
    unsigned s;
    c->cap = cap;
    c->size = 0;
    c->M = 2 * (unsigned)cap + 1;
    c->bucket = (Node **)malloc(
        c->M * sizeof(Node *));
    if (c->bucket == NULL) exit(1);
    for (s = 0; s < c->M; s++)
        c->bucket[s] = NULL;
    c->head.next = &c->tail; /* empty */
    c->tail.prev = &c->head;
}

static void unlink_node(Node *x)
{
    x->prev->next = x->next;
    x->next->prev = x->prev;
}

static void push_front(LRU *c, Node *x)
{
    x->prev = &c->head;
    x->next = c->head.next;
    c->head.next->prev = x;
    c->head.next = x;
}

static unsigned slot_of(const LRU *c,
                        int key)
{
    return (unsigned)key % c->M;
}

static Node *find(const LRU *c, int key)
{
    Node *x = c->bucket[slot_of(c, key)];
    while (x != NULL && x->key != key)
        x = x->hnext;
    return x;
}

static void hash_remove(LRU *c, Node *x)
{
    Node **pp =
        &c->bucket[slot_of(c, x->key)];
    while (*pp != x)
        pp = &(*pp)->hnext;
    *pp = x->hnext;
}

/* The value of key, or -1 if missing. */
int lru_get(LRU *c, int key)
{
    Node *x = find(c, key);
    if (x == NULL)
        return -1;
    unlink_node(x);      /* now newest */
    push_front(c, x);
    return x->val;
}

/* Values are 0 or more. A full cache
   drops its oldest. */
void lru_put(LRU *c, int key, int val)
{
    Node *x = find(c, key);
    unsigned s;
    if (x != NULL) {         /* update */
        x->val = val;
        unlink_node(x);
        push_front(c, x);
        return;
    }
    if (c->size == c->cap) { /* evict */
        Node *old = c->tail.prev;
        unlink_node(old);
        hash_remove(c, old);
        free(old);
        c->size--;
    }
    x = (Node *)malloc(sizeof(Node));
    if (x == NULL) exit(1);
    x->key = key;
    x->val = val;
    s = slot_of(c, key);
    x->hnext = c->bucket[s];  /* head */
    c->bucket[s] = x;
    push_front(c, x);
    c->size++;
}

void lru_free(LRU *c)
{
    Node *x = c->head.next, *nx;
    while (x != &c->tail) {
        nx = x->next;
        free(x);
        x = nx;
    }
    free(c->bucket);
}

int main(void)
{
    LRU c;
    lru_init(&c, 3);
    lru_put(&c, 1, 10);
    lru_put(&c, 2, 20);
    lru_put(&c, 3, 30);
    printf("get 2 -> %d\n", lru_get(&c, 2));
    lru_put(&c, 4, 40);
    printf("get 1 -> %d\n", lru_get(&c, 1));
    lru_put(&c, 3, 33);
    printf("get 3 -> %d\n", lru_get(&c, 3));
    lru_put(&c, 5, 50);
    printf("get 2 -> %d\n", lru_get(&c, 2));
    printf("get 4 -> %d\n", lru_get(&c, 4));
    printf("get 5 -> %d\n", lru_get(&c, 5));
    lru_free(&c);
    return 0;
}
