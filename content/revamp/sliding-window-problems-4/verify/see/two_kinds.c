#include <stdio.h>

#define MAXK 100   /* kinds are numbered 0 .. MAXK-1 */

/* Length of the longest window of t[] that holds
   at most 2 different kinds. */
int two_kinds(const int t[], int n)
{
    int count[MAXK] = {0};  /* per kind */
    int lo = 0, hi, kinds = 0, best = 0;
    for (hi = 0; hi < n; hi++) {
        if (count[t[hi]] == 0)
            kinds++;  /* new kind */
        count[t[hi]]++;
        while (kinds > 2) {  /* shrink */
            count[t[lo]]--;
            if (count[t[lo]] == 0)
                kinds--;  /* kind gone */
            lo++;
        }
        if (hi - lo + 1 > best)
            best = hi - lo + 1;
    }
    return best;
}

int main(void)
{
    int t[] = {2, 1, 1, 2, 3, 3, 1, 3, 3, 3, 2};
    printf("longest with 2 kinds: %d\n", two_kinds(t, 11));
    return 0;
}
