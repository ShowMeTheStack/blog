#include <stdio.h>
#include <limits.h>

#define CAP 4096  /* the heap holds at most 2n + 1 */

static void swap(int *x, int *y)
{
    int t = *x;
    *x = *y;
    *y = t;
}

/* min-heap of ints in h[0..*n-1] */
static void push(int h[], int *n, int x)
{
    int i = *n, p;

    h[i] = x;
    (*n)++;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] <= h[i])
            break;
        swap(&h[p], &h[i]);
        i = p;
    }
}

static int pop(int h[], int *n)
{
    int top = h[0], i = 0, c;

    (*n)--;
    h[0] = h[*n];
    while (2 * i + 1 < *n) {
        c = 2 * i + 1;
        if (c + 1 < *n && h[c + 1] < h[c])
            c++;
        if (h[i] <= h[c])
            break;
        swap(&h[i], &h[c]);
        i = c;
    }
    return top;
}

/* the n-th number whose only prime factors are 2, 3
   and 5; the 1st is 1. Valid for n up to 1690 */
int nth_ugly(int n)
{
    static const int f[3] = {2, 3, 5};
    int h[CAP], size = 0, x = 1, last = 0, count = 0;
    int t;

    push(h, &size, 1);
    while (count < n) {
        x = pop(h, &size);
        if (x == last)      /* 6 = 2 * 3 = 3 * 2 */
            continue;
        last = x;
        count++;
        for (t = 0; t < 3; t++)
            if (x <= INT_MAX / f[t])
                push(h, &size, x * f[t]);
    }
    return x;
}

int main(void)
{
    int n;

    printf("n = 10: %d\n", nth_ugly(10));
    printf("the first 15:");
    for (n = 1; n <= 15; n++)
        printf(" %d", nth_ugly(n));
    printf("\n");
    printf("n = 1690: %d\n", nth_ugly(1690));
    return 0;
}
