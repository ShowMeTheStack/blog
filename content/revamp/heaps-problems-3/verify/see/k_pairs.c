#include <stdio.h>

#define CAP 64   /* heap slots: 1 per row in play */

struct cand {
    int sum;
    int i;         /* index in a */
    int j;         /* index in b */
};

static void swap(struct cand *x, struct cand *y)
{
    struct cand t = *x;
    *x = *y;
    *y = t;
}

/* min-heap by sum */
static void sift_up(struct cand h[], int i)
{
    while (i > 0 && h[i].sum < h[(i - 1) / 2].sum) {
        swap(&h[i], &h[(i - 1) / 2]);
        i = (i - 1) / 2;
    }
}

static void sift_down(struct cand h[], int n, int i)
{
    int c;

    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && h[c + 1].sum < h[c].sum)
            c++;
        if (h[i].sum <= h[c].sum)
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
}

/* a and b sorted. The k pairs (a[i], b[j]) with the
   smallest sums, smallest first: out[t][0] = i,
   out[t][1] = j. Returns how many (fewer if there
   are fewer than k pairs) */
int k_smallest_pairs(const int a[], int na,
                     const int b[], int nb,
                     int k, int out[][2])
{
    struct cand h[CAP], t;
    int size = 0, got = 0, i;

    if (nb == 0)
        return 0;
    for (i = 0; i < na && i < k; i++) {
        h[size].sum = a[i] + b[0];
        h[size].i = i;
        h[size].j = 0;
        sift_up(h, size);
        size++;
    }
    while (got < k && size > 0) {
        t = h[0];
        out[got][0] = t.i;
        out[got][1] = t.j;
        got++;
        if (t.j + 1 < nb) {
            t.j++;
            t.sum = a[t.i] + b[t.j];
            h[0] = t;
        } else {
            h[0] = h[size - 1];
            size--;
        }
        sift_down(h, size, 0);
    }
    return got;
}

int main(void)
{
    int a[] = {1, 4, 9}, b[] = {2, 3, 12};
    int out[9][2], got, t;

    got = k_smallest_pairs(a, 3, b, 3, 5, out);
    printf("%d pairs:\n", got);
    for (t = 0; t < got; t++)
        printf("(%d, %d) sum %d\n", a[out[t][0]], b[out[t][1]],
               a[out[t][0]] + b[out[t][1]]);
    return 0;
}
