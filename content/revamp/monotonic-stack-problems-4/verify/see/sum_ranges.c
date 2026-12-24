#include <stdio.h>

#define MAXN 1000

/* The sum of the smallest value of every subarray, exact: n at most
   MAXN and values between -1000 and 1000, so every sum fits an int.
   The same 2 stack passes as sum_min: left[i] counts back to the
   previous strictly smaller value, right[i] up to the next smaller
   or equal one, so every subarray is counted at its rightmost
   minimum exactly once. */
static int min_sum(const int a[], int n)
{
    int left[MAXN], right[MAXN], st[MAXN];
    int top = 0, i, total = 0;
    for (i = 0; i < n; i++) {
        while (top > 0 && a[st[top - 1]] >= a[i])
            top--;
        left[i] = i - (top > 0 ? st[top - 1] : -1);
        st[top++] = i;
    }
    top = 0;
    for (i = n - 1; i >= 0; i--) {
        while (top > 0 && a[st[top - 1]] > a[i])
            top--;
        right[i] = (top > 0 ? st[top - 1] : n) - i;
        st[top++] = i;
    }
    for (i = 0; i < n; i++)
        total += a[i] * left[i] * right[i];
    return total;
}

/* range of a subarray = its largest value - its smallest value.
   Sum over every subarray = (sum of maximums) - (sum of minimums).
   The maximum of a subarray is minus the minimum of the negated
   subarray, so one function does both halves. */
int sum_ranges(const int a[], int n)
{
    int neg[MAXN], i;
    for (i = 0; i < n; i++)
        neg[i] = -a[i];
    return -min_sum(neg, n) - min_sum(a, n);
}

int main(void)
{
    int a[] = {3, -1, 4, 2};
    printf("sum of ranges = %d\n", sum_ranges(a, 4));
    return 0;
}
