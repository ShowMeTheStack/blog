#include <stdio.h>

/* Build once: P[0] = 0, P[i + 1] = P[i] + a[i]. P has n + 1 slots. */
void rs_build(const int a[], int n,
              long P[])
{
    int i;
    P[0] = 0;
    for (i = 0; i < n; i++)
        P[i + 1] = P[i] + a[i];
}

/* Sum of a[l..r], both ends included, 0 <= l <= r < n. */
long rs_query(const long P[], int l, int r)
{
    return P[r + 1] - P[l];
}

int main(void)
{
    int a[7] = {4, -1, 3, 2, -5, 6, 1};
    long P[8];
    int q[3][2] = {{0, 2}, {2, 5}, {4, 4}};
    int i, t;

    rs_build(a, 7, P);
    for (i = 0; i <= 7; i++)
        printf("%ld%c", P[i], i < 7 ? ' ' : '\n');
    for (t = 0; t < 3; t++)
        printf("sum of a[%d..%d] = %ld\n",
               q[t][0], q[t][1], rs_query(P, q[t][0], q[t][1]));
    return 0;
}
