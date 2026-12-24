#include <stdio.h>
#include <stdlib.h>

/* Values lie between -1000000000 and 1000000000 and
   0 <= t <= 1000000000, so t + 1, a bucket number
   plus or minus 1, and the difference of two values
   from neighbouring buckets all fit in an int. */

/* Bucket number of value v: floor(v / width), also
   for negative v (C division rounds toward 0). */
static int bucket(int v, int width)
{
    if (v >= 0)
        return v / width;
    return -((-(v + 1)) / width) - 1;
}

/* The window holds at most w + 1 values, one in each
   bucket. The value at position p lives in slot
   p % (w + 1); slots whose bucket numbers hash alike
   are chained. */
struct table {
    int *head;    /* head[c]: start of chain c */
    int *next;    /* next[s]: the slot after s */
    int *bkt;     /* bkt[s]: bucket number of s */
    int *val;     /* val[s]: the value in slot s */
    int *pos;     /* pos[s]: position in the array */
    int m;        /* chains: a power of 2 */
    int width;    /* t + 1 */
};

static int chain(const struct table *t, int b)
{
    return (int)((unsigned)b & (unsigned)(t->m - 1));
}

/* the slot that holds bucket b, or -1 */
static int find(const struct table *t, int b)
{
    int s = t->head[chain(t, b)];

    while (s >= 0 && t->bkt[s] != b)
        s = t->next[s];
    return s;
}

static void put_in(struct table *t, int s, int v,
                   int p)
{
    int c = chain(t, bucket(v, t->width));

    t->bkt[s] = bucket(v, t->width);
    t->val[s] = v;
    t->pos[s] = p;
    t->next[s] = t->head[c];
    t->head[c] = s;
}

static void take_out(struct table *t, int s)
{
    int *q = &t->head[chain(t, t->bkt[s])];

    while (*q != s)
        q = &t->next[*q];
    *q = t->next[s];
}

/* The slot of a value within tol of v, or -1. Same
   bucket: always close. Neighbour bucket: check. */
static int partner(const struct table *t, int v,
                   int tol)
{
    int b = bucket(v, t->width), d, s;

    s = find(t, b);
    for (d = -1; s < 0 && d <= 1; d += 2) {
        s = find(t, b + d);
        if (s >= 0 && (t->val[s] - v > tol
                       || v - t->val[s] > tol))
            s = -1;
    }
    return s;
}

static void setup(struct table *t, int slots,
                  int width)
{
    int c;

    t->m = 1;
    while (t->m < 2 * slots)
        t->m *= 2;
    t->head = malloc((size_t)t->m * sizeof(int));
    t->next = malloc((size_t)slots * sizeof(int));
    t->bkt = malloc((size_t)slots * sizeof(int));
    t->val = malloc((size_t)slots * sizeof(int));
    t->pos = malloc((size_t)slots * sizeof(int));
    t->width = width;
    for (c = 0; c < t->m; c++)
        t->head[c] = -1;
}

static void finish(struct table *t)
{
    free(t->head);
    free(t->next);
    free(t->bkt);
    free(t->val);
    free(t->pos);
}

/* Position i enters the window and position
   i - w - 1 leaves it. Returns the slot of a partner
   of a[i], or -1 after storing a[i] in the table. */
static int step(struct table *t, const int a[],
                int i, int w, int tol)
{
    int s;

    if (i > w)
        take_out(t, (i - w - 1) % (w + 1));
    s = partner(t, a[i], tol);
    if (s < 0)
        put_in(t, i % (w + 1), a[i], i);
    return s;
}

/* 1 when two positions at most w apart hold values
   at most t apart; they come back in *pi < *pj. */
int close_pair(const int a[], int n, int w, int t,
               int *pi, int *pj)
{
    struct table tb;
    int i = 0, s = -1;

    if (n < 2 || w < 1 || t < 0)
        return 0;
    if (w > n - 1)
        w = n - 1;
    setup(&tb, w + 1, t + 1);
    while (i < n && (s = step(&tb, a, i, w, t)) < 0)
        i++;
    if (s >= 0) {
        *pi = tb.pos[s];
        *pj = i;
    }
    finish(&tb);
    return s >= 0;
}

static void show(const int a[], int n, int w, int t)
{
    int i, j;

    if (close_pair(a, n, w, t, &i, &j))
        printf("w = %d, t = %d: positions %d and %d "
               "hold %d and %d\n", w, t, i, j, a[i], a[j]);
    else
        printf("w = %d, t = %d: no such pair\n", w, t);
}

int main(void)
{
    int a[] = {8, 2, 17, 5, 11, 19, 7};
    int n = (int)(sizeof a / sizeof a[0]);

    show(a, n, 3, 2);
    show(a, n, 3, 1);
    return 0;
}
