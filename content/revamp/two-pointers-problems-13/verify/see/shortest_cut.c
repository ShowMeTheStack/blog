#include <stdio.h>

/* Fewest values to cut out of a[0..n-1], all from one stretch of
   neighbours, so that what stays is in increasing order (repeats
   allowed). What stays is a sorted prefix a[0..i] joined to a
   sorted suffix a[j..n-1] with a[i] <= a[j]. */
int shortest_cut(const int a[], int n)
{
    int left = 0, right = n - 1, i = 0, j, best;
    while (left + 1 < n && a[left] <= a[left + 1])
        left++;               /* prefix grows */
    if (left >= n - 1)
        return 0;             /* sorted, or n <= 1 */
    while (right > 0 && a[right - 1] <= a[right])
        right--;              /* suffix grows */
    best = n - left - 1;      /* keep prefix only */
    if (right < best)
        best = right;         /* keep suffix only */
    j = right;
    while (i <= left && j < n) {
        if (a[i] <= a[j]) {   /* the join works */
            if (j - i - 1 < best)
                best = j - i - 1;
            i++;
        } else
            j++;              /* a[j] too small */
    }
    return best;
}

int main(void)
{
    int a[] = {1, 3, 5, 9, 4, 2, 6, 7, 10};
    printf("%d\n", shortest_cut(a, 9));
    return 0;
}
