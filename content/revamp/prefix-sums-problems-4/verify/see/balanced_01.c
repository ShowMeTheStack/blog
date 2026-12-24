#include <stdio.h>
#include <stdlib.h>

/* Longest stretch with as many 0s as 1s.
   Read a 0 as -1 and a 1 as +1; bal is the
   running total. a[i+1..j] is balanced
   exactly when bal after j equals bal after
   i. bal stays in -n..n, so an array of
   2n + 1 slots holds, for every balance,
   the FIRST index where it appeared.
   Returns the length (0 if none) and the
   bounds in *lo, *hi. */
int balanced(const int a[], int n,
             int *lo, int *hi)
{
    int *first, bal = 0, best = 0, j, s;
    first = (int *)malloc(
        (size_t)(2 * n + 1) * sizeof(int));
    if (first == NULL) exit(1);
    for (j = 0; j <= 2 * n; j++)
        first[j] = -2;         /* unseen */
    /* balance 0 before a[0], at index -1 */
    first[n] = -1;
    for (j = 0; j < n; j++) {
        bal += a[j] ? 1 : -1;
        s = bal + n;          /* its slot */
        if (first[s] == -2)
            first[s] = j;
        else if (j - first[s] > best) {
            best = j - first[s];
            *lo = first[s] + 1;
            *hi = j;
        }
    }
    free(first);
    return best;
}

int main(void)
{
    int a[] = {1, 1, 0, 1, 0, 0, 0};
    int lo = 0, hi = 0, len;
    len = balanced(a, 7, &lo, &hi);
    if (len > 0)
        printf("longest %d: a[%d..%d]\n",
               len, lo, hi);
    else
        printf("longest 0\n");
    return 0;
}
