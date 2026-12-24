#include <stdio.h>
#define MAXV 1000

/* a[0..n-1] holds values 1..MAXV. Returns the largest
   sum of a window of length k whose k values are all
   different, or 0 when no window qualifies. */
int distinct_window(const int a[],
                    int n, int k)
{
    int cnt[MAXV + 1] = {0};
    int i, sum = 0, kinds = 0, best = 0;
    if (k < 1 || k > n)
        return 0;
    for (i = 0; i < n; i++) {
        sum += a[i];      /* a[i] in */
        cnt[a[i]]++;
        if (cnt[a[i]] == 1)
            kinds++;
        if (i >= k) {     /* a[i-k] out */
            sum -= a[i - k];
            cnt[a[i - k]]--;
            if (cnt[a[i - k]] == 0)
                kinds--;
        }
        if (kinds == k && sum > best)
            best = sum;
    }
    return best;
}

int main(void)
{
    int a[] = {4, 2, 4, 5, 6, 9, 9, 3};
    printf("best sum: %d\n", distinct_window(a, 8, 4));
    return 0;
}
