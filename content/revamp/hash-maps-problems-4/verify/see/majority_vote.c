#include <stdio.h>

/* Boyer-Moore voting. Returns 1 and stores in *res a
   value that occurs more than n / 2 times, or 0.
   No table: 2 counters and 2 passes. */
int majority_vote(const int a[], int n,
                  int *res)
{
    int i, cand = 0, c = 0, total = 0;
    for (i = 0; i < n; i++) {
        if (c == 0) {
            cand = a[i];
            c = 1;
        } else if (a[i] == cand)
            c++;
        else
            c--;
    }
    for (i = 0; i < n; i++)
        if (a[i] == cand)
            total++;
    *res = cand;
    return total > n / 2;
}

int main(void)
{
    int a[] = {1, 3, 3, 1, 3, 2, 3, 3, 1};
    int r;
    if (majority_vote(a, 9, &r))
        printf("majority %d\n", r);
    else
        printf("no majority\n");
    return 0;
}
