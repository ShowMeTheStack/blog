#include <stdio.h>
#include <stdlib.h>

static int cmp_int(const void *x,
                   const void *y)
{
    int u = *(const int *)x;
    int v = *(const int *)y;
    return (u > v) - (u < v);
}

/* a[0..n-1] holds values 1..100000 (n <= 10000). One move
   adds 1 to one value; at most k moves are allowed. Returns
   the largest number of equal values that can be reached.
   Sorts a. */
int raise_equal(int a[], int n, int k)
{
    int i = 0, j, len, sum = 0, best = 0;
    qsort(a, n, sizeof a[0], cmp_int);
    for (j = 0; j < n; j++) {
        sum += a[j];      /* a[j] enters */
        len = j - i + 1;
        while (a[j] * len - sum > k) {
            sum -= a[i];  /* a[i] leaves */
            i++;
            len--;
        }
        if (len > best)
            best = len;
    }
    return best;
}

int main(void)
{
    int a[] = {3, 9, 6, 1, 4, 3};
    printf("most equal values: %d\n", raise_equal(a, 6, 5));
    return 0;
}
