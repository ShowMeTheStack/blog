#include <stdio.h>

/* A mountain is a piece of 3 or more
   neighbouring values that strictly rises,
   then strictly falls. Returns the length of
   the longest one, 0 if there is none. */
int longest_mountain(const int a[], int n)
{
    int base = 0, best = 0;
    while (base + 2 < n) {
        int i = base;
        if (a[i] >= a[i + 1]) {
            base++;             /* no climb here */
            continue;
        }
        while (i + 1 < n && a[i] < a[i + 1])
            i++;                /* climb */
        if (i + 1 < n && a[i] > a[i + 1]) {
            while (i + 1 < n && a[i] > a[i + 1])
                i++;            /* descend */
            if (i - base + 1 > best)
                best = i - base + 1;
        }
        base = i;               /* the valley */
    }
    return best;
}

int main(void)
{
    int a[] = {2, 1, 4, 7, 3, 2, 5, 6, 1, 1};
    printf("longest mountain: %d\n",
           longest_mountain(a, 10));
    return 0;
}
