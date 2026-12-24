#include <stdio.h>

#define MAXN 64

/* Length of the longest strictly increasing
   subsequence. len[i] = longest one that ends
   exactly at a[i]. */
int lis(const int a[], int n)
{
    int len[MAXN], i, j, best = 0;
    for (i = 0; i < n; i++) {
        len[i] = 1;
        for (j = 0; j < i; j++)
            if (a[j] < a[i] && len[j] + 1 > len[i])
                len[i] = len[j] + 1;
        if (len[i] > best)
            best = len[i];
    }
    return best;
}

int main(void)
{
    int a[] = {5, 2, 8, 6, 3, 7, 9, 1};
    printf("%d\n", lis(a, 8));
    return 0;
}
