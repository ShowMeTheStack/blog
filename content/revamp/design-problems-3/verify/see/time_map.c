#include <stdio.h>
#include <stdlib.h>

/* Every key owns a series: its times (always
   increasing) and the value set at each time.
   The series of one bucket form a chain. */
typedef struct Series {
    int key, n, cap;
    int *t, *v;
    struct Series *next;
} Series;

typedef struct {
    unsigned M;
    Series **bucket;
} TimeMap;

void tmap_init(TimeMap *m, unsigned M)
{
    unsigned b;
    m->M = M;
    m->bucket = (Series **)malloc(
        M * sizeof(Series *));
    if (m->bucket == NULL) exit(1);
    for (b = 0; b < M; b++)
        m->bucket[b] = NULL;
}

static Series *tm_find(const TimeMap *m, int key)
{
    Series *s = m->bucket[(unsigned)key % m->M];
    while (s != NULL && s->key != key)
        s = s->next;
    return s;
}

/* t is larger than every earlier time of key */
void tmap_set(TimeMap *m, int key, int val,
              int t)
{
    Series *s = tm_find(m, key);
    if (s == NULL) {            /* a new key */
        unsigned b = (unsigned)key % m->M;
        s = (Series *)malloc(sizeof(Series));
        if (s == NULL) exit(1);
        s->key = key;
        s->n = 0;
        s->cap = 4;
        s->t = (int *)malloc(4 * sizeof(int));
        s->v = (int *)malloc(4 * sizeof(int));
        if (s->t == NULL || s->v == NULL)
            exit(1);
        s->next = m->bucket[b];
        m->bucket[b] = s;
    }
    if (s->n == s->cap) {       /* grow x2 */
        s->cap *= 2;
        s->t = (int *)realloc(s->t,
                   s->cap * sizeof(int));
        s->v = (int *)realloc(s->v,
                   s->cap * sizeof(int));
        if (s->t == NULL || s->v == NULL)
            exit(1);
    }
    s->t[s->n] = t;             /* at the end */
    s->v[s->n] = val;
    s->n++;
}

/* the value with the largest time <= t,
   or -1 when key has none that early */
int tmap_get(const TimeMap *m, int key, int t)
{
    Series *s = tm_find(m, key);
    int lo = 0, hi, mid;
    if (s == NULL)
        return -1;
    hi = s->n;    /* first index with time > t */
    while (lo < hi) {
        mid = lo + (hi - lo) / 2;
        if (s->t[mid] <= t)
            lo = mid + 1;
        else
            hi = mid;
    }
    return lo == 0 ? -1 : s->v[lo - 1];
}

void tmap_free(TimeMap *m)
{
    unsigned b;
    Series *s, *nx;
    for (b = 0; b < m->M; b++)
        for (s = m->bucket[b]; s != NULL; s = nx) {
            nx = s->next;
            free(s->t);
            free(s->v);
            free(s);
        }
    free(m->bucket);
}

int main(void)
{
    TimeMap m;
    tmap_init(&m, 7);
    tmap_set(&m, 7, 100, 1);
    tmap_set(&m, 7, 101, 4);
    tmap_set(&m, 7, 102, 9);
    tmap_set(&m, 3, 500, 12);
    printf("get(7, 4) -> %d\n", tmap_get(&m, 7, 4));
    printf("get(7, 8) -> %d\n", tmap_get(&m, 7, 8));
    printf("get(7, 9) -> %d\n", tmap_get(&m, 7, 9));
    printf("get(7, 0) -> %d\n", tmap_get(&m, 7, 0));
    printf("get(3, 20) -> %d\n", tmap_get(&m, 3, 20));
    printf("get(9, 5) -> %d\n", tmap_get(&m, 9, 5));
    tmap_free(&m);
    return 0;
}
