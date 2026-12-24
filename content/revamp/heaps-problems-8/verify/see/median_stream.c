#include <stdio.h>

#define HALF 64

/* lo is a max-heap holding the smaller half of
   the values, hi a min-heap holding the larger
   half. Always nlo == nhi or nlo == nhi + 1. */
struct median {
    int lo[HALF];
    int nlo;
    int hi[HALF];
    int nhi;
};

void max_push(int h[], int *n, int x)
{
    int i = (*n)++, p, t;
    h[i] = x;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] >= h[i])
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

int max_pop(int h[], int *n)
{
    int top = h[0], i = 0, c, t;
    h[0] = h[--(*n)];
    for (;;) {
        c = 2 * i + 1;
        if (c >= *n)
            break;
        if (c + 1 < *n && h[c + 1] > h[c])
            c++;
        if (h[i] >= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

/* the same two functions for a min-heap: only
   the three comparisons are turned round */
void min_push(int h[], int *n, int x)
{
    int i = (*n)++, p, t;
    h[i] = x;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] <= h[i])
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

int min_pop(int h[], int *n)
{
    int top = h[0], i = 0, c, t;
    h[0] = h[--(*n)];
    for (;;) {
        c = 2 * i + 1;
        if (c >= *n)
            break;
        if (c + 1 < *n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

void median_init(struct median *m)
{
    m->nlo = 0;
    m->nhi = 0;
}

/* The new value goes through lo into hi, and if
   hi got bigger than lo, its smallest comes back. */
void median_add(struct median *m, int x)
{
    int t;
    max_push(m->lo, &m->nlo, x);
    t = max_pop(m->lo, &m->nlo);
    min_push(m->hi, &m->nhi, t);
    if (m->nhi > m->nlo) {
        t = min_pop(m->hi, &m->nhi);
        max_push(m->lo, &m->nlo, t);
    }
}

/* the median of the values added so far
   (at least one) */
double median_get(const struct median *m)
{
    if (m->nlo > m->nhi)
        return m->lo[0];
    return ((double)m->lo[0] + m->hi[0]) / 2.0;
}

int main(void)
{
    struct median m;
    int in[] = {6, 10, 2, 8, 4, 12};
    int i;
    median_init(&m);
    for (i = 0; i < 6; i++) {
        median_add(&m, in[i]);
        printf("add %d: median %.1f\n", in[i], median_get(&m));
    }
    return 0;
}
