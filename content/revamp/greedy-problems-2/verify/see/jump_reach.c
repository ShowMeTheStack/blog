#include <stdio.h>

/* a[i] is the longest hop allowed from cell i.
   Returns 1 if the last cell can be reached
   from cell 0, otherwise 0. n is at least 1. */
int can_reach(const int a[], int n)
{
    int reach = 0, i;
    for (i = 0; i < n; i++) {
        if (i > reach)
            return 0;
        if (i + a[i] > reach)
            reach = i + a[i];
        if (reach >= n - 1)
            return 1;
    }
    return 0;
}

int main(void)
{
    int a[] = {2, 4, 1, 0, 0, 3, 1};
    int b[] = {2, 1, 0, 0, 5};
    int r1, r2;
    r1 = can_reach(a, 7);
    r2 = can_reach(b, 5);
    printf("first row: %s\n", r1 ? "yes" : "no");
    printf("second row: %s\n", r2 ? "yes" : "no");
    return 0;
}
