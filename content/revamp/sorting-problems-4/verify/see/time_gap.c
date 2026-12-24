#include <stdio.h>
#include <stdlib.h>

#define DAY 1440

static int cmp_int(const void *x, const void *y)
{
    int u = *(const int *)x, v = *(const int *)y;
    return (u > v) - (u < v);
}

/* "HH:MM" (24 hour clock) -> minutes since 00:00 */
static int to_minutes(const char *t)
{
    int h = (t[0] - '0') * 10 + (t[1] - '0');
    int min = (t[3] - '0') * 10 + (t[4] - '0');
    return h * 60 + min;
}

/* n >= 2 clock times. m is a work array of n ints.
   Returns the smallest gap in minutes between any
   two of the times, going round the clock. */
int time_gap(const char *t[], int n, int m[])
{
    int i, best = DAY;
    for (i = 0; i < n; i++)
        m[i] = to_minutes(t[i]);
    qsort(m, n, sizeof m[0], cmp_int);
    for (i = 1; i < n; i++)
        if (m[i] - m[i - 1] < best)
            best = m[i] - m[i - 1];
    /* the pair that goes past midnight */
    if (m[0] + DAY - m[n - 1] < best)
        best = m[0] + DAY - m[n - 1];
    return best;
}

int main(void)
{
    const char *t[] = {"13:00", "23:45", "08:30", "00:15", "09:15"};
    int m[5];
    printf("smallest gap = %d minutes\n", time_gap(t, 5, m));
    return 0;
}
