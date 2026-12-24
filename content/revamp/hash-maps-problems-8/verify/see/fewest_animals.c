#include <stdio.h>

#define MAXA 1000  /* every answer is below MAXA */

/* a[i] is the answer of animal i to "how many OTHER
   animals have your colour". Returns the fewest animals
   that can give exactly these answers. seats[k] = empty
   places left in the newest colour group of answer k. */
int fewest_animals(const int a[], int n)
{
    static int seats[MAXA];
    int i, k, total = 0;
    for (k = 0; k < MAXA; k++)
        seats[k] = 0;
    for (i = 0; i < n; i++) {
        k = a[i];
        if (seats[k] > 0) {
            seats[k]--;        /* joins an open group */
        } else {
            total += k + 1;    /* a new group of k + 1 */
            seats[k] = k;      /* the other k seats */
        }
    }
    return total;
}

int main(void)
{
    int a[] = {1, 1, 2, 2, 2, 2, 0};
    printf("%d animals\n", fewest_animals(a, 7));
    return 0;
}
