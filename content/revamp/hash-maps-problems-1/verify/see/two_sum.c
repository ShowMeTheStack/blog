#include <stdio.h>
#include <stdlib.h>

/* A small hash map from int to int, as in the
   hashing episode: chaining, with the entries
   kept in arrays (one malloc). */
struct map {
    int m;                   /* number of buckets */
    /* entries stored so far */
    int count;
    /* head[b]: first entry of bucket b, or -1 */
    int *head;
    /* entry e: key[e], val[e], next[e] */
    int *next, *key, *val;
};

/* room for n entries */
static int map_init(struct map *t, int n)
{
    int b;
    t->m = 2 * n + 1;
    t->count = 0;
    t->head = malloc(sizeof(int) *
                     (size_t)(t->m + 3 * n));
    if (t->head == NULL)
        return 0;
    t->next = t->head + t->m;
    t->key = t->next + n;
    t->val = t->key + n;
    for (b = 0; b < t->m; b++)
        t->head[b] = -1;
    return 1;
}

static void map_free(struct map *t)
{
    free(t->head);
}

static int bucket(const struct map *t, int key)
{
    /* never negative */
    return ((key % t->m) + t->m) % t->m;
}

/* the entry holding key, or -1 */
static int map_find(const struct map *t, int key)
{
    int e;
    for (e = t->head[bucket(t, key)]; e >= 0;
         e = t->next[e])
        if (t->key[e] == key)
            return e;
    return -1;
}

/* a new entry at the front of its chain (look
   first if the key may be there already) */
static void map_put(struct map *t, int key, int val)
{
    int e = t->count++, b = bucket(t, key);
    t->key[e] = key;
    t->val[e] = val;
    t->next[e] = t->head[b];
    t->head[b] = e;
}

/* Positions i < j with a[i] + a[j] == target
   (values and target at most 10^9, so that
   target - a[j] fits in int). Returns 1 and
   stores them in *pi and *pj, or returns 0. */
int two_sum(const int a[], int n, int target,
            int *pi, int *pj)
{
    struct map t;
    int j, e, found = 0;
    if (n < 2 || !map_init(&t, n))
        return 0;
    for (j = 0; j < n && !found; j++) {
        /* seen before? */
        e = map_find(&t, target - a[j]);
        if (e >= 0) {
            *pi = t.val[e];
            *pj = j;
            found = 1;
        } else
            /* remember after */
            map_put(&t, a[j], j);
    }
    map_free(&t);
    return found;
}

int main(void)
{
    int a[5] = {7, 3, 5, 3, 8};
    int i, j;
    if (two_sum(a, 5, 6, &i, &j))
        printf("positions %d and %d\n", i, j);
    else
        printf("no pair\n");
    return 0;
}
