#include <stdio.h>
#include <stdlib.h>

/* Chained hash map: prefix sum -> how many times it occurred. */
typedef struct Entry {
    long key;
    long count;
    struct Entry *next;
} Entry;

typedef struct {
    Entry **bucket;
    unsigned long M;
} Map;

static void map_init(Map *m, unsigned long M)
{
    unsigned long s;
    m->M = M;
    m->bucket = (Entry **)malloc(M * sizeof(Entry *));
    if (m->bucket == NULL) exit(1);
    for (s = 0; s < M; s++)
        m->bucket[s] = NULL;
}

static Entry *map_find(const Map *m, long key)
{
    Entry *e;
    for (e = m->bucket[(unsigned long)key % m->M]; e != NULL; e = e->next)
        if (e->key == key)
            return e;
    return NULL;
}

static void map_add(Map *m, long key)
{
    Entry *e = map_find(m, key);
    unsigned long s;
    if (e != NULL) {
        e->count++;
        return;
    }
    e = (Entry *)malloc(sizeof(Entry));
    if (e == NULL) exit(1);
    s = (unsigned long)key % m->M;
    e->key = key;
    e->count = 1;
    e->next = m->bucket[s];
    m->bucket[s] = e;
}

static void map_free(Map *m)
{
    unsigned long s;
    Entry *e, *nx;
    for (s = 0; s < m->M; s++)
        for (e = m->bucket[s]; e != NULL; e = nx) {
            nx = e->next;
            free(e);
        }
    free(m->bucket);
}

/* How many subarrays of a[0..n-1] have sum exactly k? */
long sum_k_count(const int a[], int n, long k)
{
    Map m;
    long P = 0, count = 0;
    int j;
    map_init(&m, 2 * (unsigned long)n + 2);
    map_add(&m, 0);     /* the empty prefix */
    for (j = 0; j < n; j++) {
        Entry *e;
        P += a[j];      /* P up to a[j] */
        e = map_find(&m, P - k); /* first */
        if (e != NULL)
            count += e->count;
        map_add(&m, P);     /* then insert */
    }
    map_free(&m);
    return count;
}

int main(void)
{
    int a[7] = {2, 3, -1, 2, -4, 3, 1};
    printf("subarrays with sum 4: %ld\n", sum_k_count(a, 7, 4));
    return 0;
}
