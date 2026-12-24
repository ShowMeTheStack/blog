#include <stdio.h>

#define MAXS 4000

/* Can the numbers (all >= 0) be split into two groups
   with the same sum? ok[s] = 1 when some group of the
   numbers seen so far adds up to exactly s. */
int equal_halves(const int a[], int n)
{
    int ok[MAXS + 1], total = 0, half, i, s;
    for (i = 0; i < n; i++)
        total += a[i];
    if (total % 2 != 0)
        return 0;
    half = total / 2;
    for (s = 0; s <= half; s++)
        ok[s] = 0;
    ok[0] = 1;
    for (i = 0; i < n; i++)
        for (s = half; s >= a[i]; s--)
            if (ok[s - a[i]])
                ok[s] = 1;
    return ok[half];
}

int main(void)
{
    int a[] = {3, 1, 5, 9, 12};
    printf("%s\n", equal_halves(a, 5) ? "yes" : "no");
    return 0;
}
