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

/* 1 if some value occurs twice in a[0 .. n-1],
   else 0. */
int has_repeat(const int a[], int n)
{
    struct map t;
    int i, dup = 0;
    if (n < 2 || !map_init(&t, n))
        return 0;
    for (i = 0; i < n && !dup; i++) {
        /* seen before? */
        if (map_find(&t, a[i]) >= 0)
            dup = 1;
        else
            /* a set: the value is not used */
            map_put(&t, a[i], i);
    }
    map_free(&t);
    return dup;
}

int main(void)
{
    int a[6] = {4, 9, 2, 7, 9, 5};
    printf("repeat: %d\n", has_repeat(a, 6));
    return 0;
}
