#include <stdio.h>
#include <stdlib.h>

/* A set of ints with insert, remove and a
   random pick, each O(1): the values sit
   packed in an array, and a hash map (one
   chain per bucket) tells where each one is. */
typedef struct Item {
    int val, idx;         /* a[idx] == val */
    struct Item *next;    /* same bucket */
} Item;

typedef struct {
    int *a, n, maxn;      /* values a[0..n-1] */
    unsigned M;
    Item **bucket;
} RSet;

static unsigned rs_seed = 7u;

/* our own small random, same on every run */
static unsigned rs_rand(void)
{
    rs_seed = rs_seed * 1103515245u + 12345u;
    return (rs_seed >> 16) % 32768u;
}

void rset_init(RSet *s, int maxn)
{
    unsigned b;
    s->n = 0;
    s->maxn = maxn;
    s->a = (int *)malloc(maxn * sizeof(int));
    s->M = 2 * (unsigned)maxn + 1;
    s->bucket = (Item **)malloc(
        s->M * sizeof(Item *));
    if (s->a == NULL || s->bucket == NULL)
        exit(1);
    for (b = 0; b < s->M; b++)
        s->bucket[b] = NULL;
}

static Item *rs_find(const RSet *s, int v)
{
    Item *x = s->bucket[(unsigned)v % s->M];
    while (x != NULL && x->val != v)
        x = x->next;
    return x;
}

/* 1 if v was added, 0 if it was there */
int rset_insert(RSet *s, int v)
{
    Item *x;
    unsigned b;
    if (rs_find(s, v) != NULL)
        return 0;
    if (s->n == s->maxn)
        exit(1);                /* full */
    x = (Item *)malloc(sizeof(Item));
    if (x == NULL) exit(1);
    x->val = v;
    x->idx = s->n;              /* the end */
    s->a[s->n] = v;
    s->n++;
    b = (unsigned)v % s->M;
    x->next = s->bucket[b];
    s->bucket[b] = x;
    return 1;
}

/* 1 if v was removed, 0 if it was absent */
int rset_remove(RSet *s, int v)
{
    Item *x = rs_find(s, v), **pp;
    int last;
    if (x == NULL)
        return 0;
    last = s->a[s->n - 1];      /* fills the hole */
    s->a[x->idx] = last;
    rs_find(s, last)->idx = x->idx;
    s->n--;
    pp = &s->bucket[(unsigned)v % s->M];
    while (*pp != x)
        pp = &(*pp)->next;
    *pp = x->next;              /* out of the chain */
    free(x);
    return 1;
}

/* any of the n values, each equally likely */
int rset_random(const RSet *s)
{
    return s->a[rs_rand() % (unsigned)s->n];
}

void rset_free(RSet *s)
{
    unsigned b;
    Item *x, *nx;
    for (b = 0; b < s->M; b++)
        for (x = s->bucket[b]; x != NULL; x = nx) {
            nx = x->next;
            free(x);
        }
    free(s->bucket);
    free(s->a);
}

int main(void)
{
    RSet s;
    int i;
    rset_init(&s, 8);
    printf("insert 10 -> %d\n", rset_insert(&s, 10));
    printf("insert 20 -> %d\n", rset_insert(&s, 20));
    printf("insert 30 -> %d\n", rset_insert(&s, 30));
    printf("insert 20 -> %d\n", rset_insert(&s, 20));
    printf("remove 10 -> %d\n", rset_remove(&s, 10));
    printf("remove 40 -> %d\n", rset_remove(&s, 40));
    printf("insert 40 -> %d\n", rset_insert(&s, 40));
    printf("remove 30 -> %d\n", rset_remove(&s, 30));
    printf("a =");
    for (i = 0; i < s.n; i++)
        printf(" %d", s.a[i]);
    printf("\nrandom:");
    for (i = 0; i < 6; i++)
        printf(" %d", rset_random(&s));
    printf("\n");
    rset_free(&s);
    return 0;
}
