#include <stdio.h>
#include <stdlib.h>

/* A node lives in two structures: the list
   of its frequency (prev, next) and a hash
   chain (hnext). */
typedef struct Node {
    int key, val, freq;
    struct Node *prev, *next, *hnext;
} Node;

typedef struct {
    Node head, tail;         /* sentinels */
    int len;
} List;

typedef struct {
    int cap, size;
    int minf;            /* lowest freq in use */
    unsigned M;          /* buckets */
    Node **bucket;
    List **lists;        /* lists[f]: freq f */
    int nl;              /* slots in lists */
} LFU;

static List *list_new(void)
{
    List *l = (List *)malloc(sizeof(List));
    if (l == NULL) exit(1);
    l->head.next = &l->tail;
    l->tail.prev = &l->head;
    l->len = 0;
    return l;
}

/* the list of frequency f, made on demand
   (the array of lists doubles as needed) */
static List *list_of(LFU *c, int f)
{
    if (f >= c->nl) {        /* grow */
        List **p;
        int i, nn = 2 * f;
        p = (List **)realloc(c->lists,
                nn * sizeof *p);
        if (p == NULL) exit(1);
        for (i = c->nl; i < nn; i++)
            p[i] = NULL;
        c->lists = p;
        c->nl = nn;
    }
    if (c->lists[f] == NULL)
        c->lists[f] = list_new();
    return c->lists[f];
}

void lfu_init(LFU *c, int cap)
{
    unsigned s;
    c->cap = cap;
    c->size = 0;
    c->minf = 0;
    c->M = 2 * (unsigned)cap + 1;
    c->bucket = (Node **)malloc(
        c->M * sizeof(Node *));
    if (c->bucket == NULL) exit(1);
    for (s = 0; s < c->M; s++)
        c->bucket[s] = NULL;
    c->lists = NULL;
    c->nl = 0;
}

static void unlink_node(List *l, Node *x)
{
    x->prev->next = x->next;
    x->next->prev = x->prev;
    l->len--;
}

static void push_front(List *l, Node *x)
{
    x->prev = &l->head;
    x->next = l->head.next;
    l->head.next->prev = x;
    l->head.next = x;
    l->len++;
}

static unsigned slot_of(const LFU *c,
                        int key)
{
    return (unsigned)key % c->M;
}

static Node *find(const LFU *c, int key)
{
    Node *x = c->bucket[slot_of(c, key)];
    while (x != NULL && x->key != key)
        x = x->hnext;
    return x;
}

static void hash_remove(LFU *c, Node *x)
{
    Node **pp =
        &c->bucket[slot_of(c, x->key)];
    while (*pp != x)
        pp = &(*pp)->hnext;
    *pp = x->hnext;
}

/* One more use: x climbs to the next list.
   If it left the lowest list empty, the
   lowest frequency in use is one higher. */
static void touch(LFU *c, Node *x)
{
    List *l = c->lists[x->freq];
    unlink_node(l, x);
    if (l->len == 0 && c->minf == x->freq)
        c->minf++;
    x->freq++;
    push_front(list_of(c, x->freq), x);
}

/* The value of key, or -1 if missing. */
int lfu_get(LFU *c, int key)
{
    Node *x = find(c, key);
    if (x == NULL)
        return -1;
    touch(c, x);
    return x->val;
}

/* Values are 0 or more. A full cache drops
   the least used key; among equals, the one
   used longest ago. */
void lfu_put(LFU *c, int key, int val)
{
    Node *x;
    unsigned s;
    if (c->cap == 0)
        return;
    x = find(c, key);
    if (x != NULL) {         /* update */
        x->val = val;
        touch(c, x);
        return;
    }
    if (c->size == c->cap) { /* evict */
        List *l = c->lists[c->minf];
        Node *old = l->tail.prev;
        unlink_node(l, old);
        hash_remove(c, old);
        free(old);
        c->size--;
    }
    x = (Node *)malloc(sizeof(Node));
    if (x == NULL) exit(1);
    x->key = key;
    x->val = val;
    x->freq = 1;
    s = slot_of(c, key);
    x->hnext = c->bucket[s];  /* head */
    c->bucket[s] = x;
    push_front(list_of(c, 1), x);
    c->minf = 1;
    c->size++;
}

void lfu_free(LFU *c)
{
    int f;
    for (f = 0; f < c->nl; f++) {
        List *l = c->lists[f];
        Node *x, *nx;
        if (l == NULL)
            continue;
        for (x = l->head.next; x != &l->tail;
             x = nx) {
            nx = x->next;
            free(x);
        }
        free(l);
    }
    free(c->lists);
    free(c->bucket);
}

int main(void)
{
    LFU c;
    lfu_init(&c, 2);
    lfu_put(&c, 5, 50);
    lfu_put(&c, 7, 70);
    printf("get 5 -> %d\n", lfu_get(&c, 5));
    printf("get 5 -> %d\n", lfu_get(&c, 5));
    lfu_put(&c, 9, 90);
    printf("get 7 -> %d\n", lfu_get(&c, 7));
    printf("get 9 -> %d\n", lfu_get(&c, 9));
    lfu_put(&c, 9, 99);
    lfu_put(&c, 11, 110);
    printf("get 5 -> %d\n", lfu_get(&c, 5));
    printf("get 9 -> %d\n", lfu_get(&c, 9));
    printf("get 11 -> %d\n", lfu_get(&c, 11));
    lfu_free(&c);
    return 0;
}
