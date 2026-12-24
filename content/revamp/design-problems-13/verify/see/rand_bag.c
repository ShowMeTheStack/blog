#include <stdio.h>
#include <stdlib.h>

/* A bag of ints (a value may be in it many
   times) with insert, remove and a random
   pick, each O(1). The copies sit packed in
   a[0..n-1]; the map says, for each value,
   at which indexes its copies sit. */
typedef struct Entry {
    int val;
    int *pos, cnt, room;  /* its indexes */
    struct Entry *next;   /* same bucket */
} Entry;

typedef struct {
    int val;
    int slot;   /* pos[slot] of val's entry
                   is this index */
} Cell;

typedef struct {
    Cell *a;
    int n, maxn;          /* a[0..n-1] used */
    unsigned M;
    Entry **bucket;
} Bag;

static unsigned rs_seed = 7u;

/* our own small random, same every run */
static unsigned rs_rand(void)
{
    rs_seed = rs_seed * 1103515245u + 12345u;
    return (rs_seed >> 16) % 32768u;
}

void bag_init(Bag *s, int maxn)
{
    unsigned b;
    s->n = 0;
    s->maxn = maxn;
    s->a = (Cell *)malloc(
        maxn * sizeof(Cell));
    s->M = 2 * (unsigned)maxn + 1;
    s->bucket = (Entry **)malloc(
        s->M * sizeof(Entry *));
    if (s->a == NULL || s->bucket == NULL)
        exit(1);
    for (b = 0; b < s->M; b++)
        s->bucket[b] = NULL;
}

static Entry *bag_find(const Bag *s, int v)
{
    unsigned b = (unsigned)v % s->M;
    Entry *e = s->bucket[b];
    while (e != NULL && e->val != v)
        e = e->next;
    return e;
}

/* a new entry for v, room for 1 index */
static Entry *entry_new(Bag *s, int v)
{
    unsigned b = (unsigned)v % s->M;
    Entry *e;
    e = (Entry *)malloc(sizeof(Entry));
    if (e == NULL) exit(1);
    e->val = v;
    e->cnt = 0;
    e->room = 1;
    e->pos = (int *)malloc(sizeof(int));
    if (e->pos == NULL) exit(1);
    e->next = s->bucket[b];
    s->bucket[b] = e;
    return e;
}

/* 1 if v was not in the bag before */
int bag_insert(Bag *s, int v)
{
    Entry *e = bag_find(s, v);
    int fresh = e == NULL;
    if (s->n == s->maxn)
        exit(1);                /* full */
    if (fresh)
        e = entry_new(s, v);
    if (e->cnt == e->room) {    /* grow */
        e->room *= 2;
        e->pos = (int *)realloc(e->pos,
                 e->room * sizeof(int));
        if (e->pos == NULL) exit(1);
    }
    e->pos[e->cnt] = s->n;    /* the end */
    s->a[s->n].val = v;
    s->a[s->n].slot = e->cnt;
    e->cnt++;
    s->n++;
    return fresh;
}

/* 1 if one copy of v was removed */
int bag_remove(Bag *s, int v)
{
    Entry *e = bag_find(s, v), **pp;
    int p, last;
    if (e == NULL)
        return 0;
    p = e->pos[e->cnt - 1];   /* the hole */
    e->cnt--;
    last = s->n - 1;
    if (p != last) {          /* fill it */
        Cell c = s->a[last];
        s->a[p] = c;
        bag_find(s, c.val)->pos[c.slot] = p;
    }
    s->n--;
    if (e->cnt == 0) {        /* v is gone */
        pp = &s->bucket[(unsigned)v % s->M];
        while (*pp != e)
            pp = &(*pp)->next;
        *pp = e->next;
        free(e->pos);
        free(e);
    }
    return 1;
}

/* any of the n copies, each equally likely:
   a value with 2 copies is picked twice as
   often as one with 1 */
int bag_random(const Bag *s)
{
    unsigned r = rs_rand() % (unsigned)s->n;
    return s->a[r].val;
}

void bag_free(Bag *s)
{
    unsigned b;
    Entry *e, *ne;
    for (b = 0; b < s->M; b++)
        for (e = s->bucket[b]; e != NULL; e = ne) {
            ne = e->next;
            free(e->pos);
            free(e);
        }
    free(s->bucket);
    free(s->a);
}

int main(void)
{
    Bag s;
    int i;
    bag_init(&s, 8);
    printf("insert 10 -> %d\n", bag_insert(&s, 10));
    printf("insert 20 -> %d\n", bag_insert(&s, 20));
    printf("insert 10 -> %d\n", bag_insert(&s, 10));
    printf("insert 30 -> %d\n", bag_insert(&s, 30));
    printf("remove 20 -> %d\n", bag_remove(&s, 20));
    printf("remove 40 -> %d\n", bag_remove(&s, 40));
    printf("insert 10 -> %d\n", bag_insert(&s, 10));
    printf("remove 10 -> %d\n", bag_remove(&s, 10));
    printf("a =");
    for (i = 0; i < s.n; i++)
        printf(" %d", s.a[i].val);
    printf("\nrandom:");
    for (i = 0; i < 6; i++)
        printf(" %d", bag_random(&s));
    printf("\n");
    bag_free(&s);
    return 0;
}
