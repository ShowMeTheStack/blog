#include <stdio.h>
#include <stdlib.h>

#define LO 0    /* smaller half, largest on top */
#define HI 1    /* larger half, smallest on top */

/* A heap of positions into the array a. With sign 1
   the position of the largest value is on top, with
   sign -1 the position of the smallest value. */
struct heap {
    const int *a;
    int *at;        /* at[0..n-1]: positions in a */
    int n;
    int sign;
};

/* does the value at position p rank above q? */
static int above(const struct heap *h, int p, int q)
{
    if (h->sign > 0)
        return h->a[p] > h->a[q];
    return h->a[p] < h->a[q];
}

static void hpush(struct heap *h, int p)
{
    int i = h->n++, up;

    while (i > 0) {
        up = (i - 1) / 2;
        if (!above(h, p, h->at[up]))
            break;
        h->at[i] = h->at[up];
        i = up;
    }
    h->at[i] = p;
}

static void hpop(struct heap *h)
{
    int p = h->at[--h->n], i = 0, c;

    while ((c = 2 * i + 1) < h->n) {
        if (c + 1 < h->n
            && above(h, h->at[c + 1], h->at[c]))
            c++;
        if (!above(h, h->at[c], p))
            break;
        h->at[i] = h->at[c];
        i = c;
    }
    h->at[i] = p;
}

/* The position on top, after throwing away tops
   that have left the window (positions <= gone). */
static int top(struct heap *h, int gone)
{
    while (h->n > 0 && h->at[0] <= gone)
        hpop(h);
    return h->at[0];
}

struct halves {
    struct heap h[2];   /* h[LO] and h[HI] */
    int live[2];        /* in the window, per side */
    int *side;          /* side[p]: LO or HI */
    int k;
};

static void put(struct halves *w, int s, int p)
{
    hpush(&w->h[s], p);
    w->side[p] = s;
    w->live[s]++;
}

/* the top of side s moves to the other side */
static void shift(struct halves *w, int s, int gone)
{
    int p = top(&w->h[s], gone);

    hpop(&w->h[s]);
    w->live[s]--;
    put(w, 1 - s, p);
}

/* Position i enters the window and position i - k
   leaves it (when i >= k). The new value joins the
   smaller half when it is at most the half's largest
   value. Then the two halves are balanced again:
   live[LO] is live[HI] or live[HI] + 1. */
static void slide(struct halves *w, int i)
{
    const int *a = w->h[LO].a;
    int gone = i - w->k;

    if (w->live[LO] == 0
        || a[i] <= a[top(&w->h[LO], gone - 1)])
        put(w, LO, i);
    else
        put(w, HI, i);
    if (gone >= 0)
        w->live[w->side[gone]]--;
    if (w->live[LO] > w->live[HI] + 1)
        shift(w, LO, gone);
    else if (w->live[HI] > w->live[LO])
        shift(w, HI, gone);
}

/* The window's median: for odd k the top of the
   smaller half, for even k the mean of both tops. */
static double median(struct halves *w, int gone)
{
    const int *a = w->h[LO].a;
    int m = a[top(&w->h[LO], gone)];

    if (w->k % 2 == 1)
        return m;
    return (m + (double)a[top(&w->h[HI], gone)]) / 2;
}

/* Each heap gets room for 2n positions: every
   position is pushed once, and shifted at most once
   per slide, so no heap ever holds more. */
static void setup(struct halves *w, const int a[],
                  int n, int k)
{
    size_t cap = (size_t)(2 * n + 1);
    int s;

    for (s = 0; s < 2; s++) {
        w->h[s].a = a;
        w->h[s].at = malloc(cap * sizeof(int));
        w->h[s].n = 0;
        w->h[s].sign = s == LO ? 1 : -1;
        w->live[s] = 0;
    }
    w->side = malloc((size_t)(n + 1) * sizeof(int));
    w->k = k;
}

static void finish(struct halves *w)
{
    free(w->h[LO].at);
    free(w->h[HI].at);
    free(w->side);
}

/* out[j] = median of a[j .. j + k - 1] for every
   window of k values; returns how many windows. */
int window_medians(const int a[], int n, int k,
                   double out[])
{
    struct halves w;
    int i, m = 0;

    if (k < 1 || k > n)
        return 0;
    setup(&w, a, n, k);
    for (i = 0; i < n; i++) {
        slide(&w, i);
        if (i >= k - 1)
            out[m++] = median(&w, i - k);
    }
    finish(&w);
    return m;
}

static void show(const int a[], int n, int k)
{
    double out[16];
    int m = window_medians(a, n, k, out), j;

    printf("k = %d:", k);
    for (j = 0; j < m; j++)
        printf(" %.1f", out[j]);
    printf("\n");
}

int main(void)
{
    int a[] = {4, 2, 9, 7, 1, 6, 8};
    int n = (int)(sizeof a / sizeof a[0]);

    show(a, n, 4);
    show(a, n, 3);
    return 0;
}
