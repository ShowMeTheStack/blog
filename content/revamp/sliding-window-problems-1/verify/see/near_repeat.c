#include <stdio.h>

/* Values are between 0 and 999. Returns the first position whose value also
   occurs at most k cells before it, or -1 when no 2 equal values are that close. */
int near_repeat(const int a[], int n, int k)
{
    int count[1000] = {0};
    int right;
    for (right = 0; right < n; right++) {
        if (right > k)
            count[a[right - k - 1]]--;
        if (count[a[right]] > 0)
            return right;
        count[a[right]]++;
    }
    return -1;
}

int main(void)
{
    int a[] = {7, 2, 5, 7, 1, 5, 1};
    int q = near_repeat(a, 7, 2), p;
    if (q < 0) {
        printf("no repeat within distance 2\n");
        return 0;
    }
    p = q - 1;
    while (a[p] != a[q])
        p--;
    printf("repeat within distance 2: a[%d] = a[%d] = %d\n", p, q, a[q]);
    return 0;
}
