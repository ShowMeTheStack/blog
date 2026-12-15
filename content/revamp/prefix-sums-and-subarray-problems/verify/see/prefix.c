#include <stdio.h>

#define N 6

int main(void) {
    int a[N] = {2, 5, 1, 4, 3, 6};
    long P[N + 1];          /* P[i] = a[0] + ... + a[i-1] */
    int q[2][2] = {{1, 3}, {2, 5}};
    int i, t, l, r;

    P[0] = 0;
    for (i = 0; i < N; i++)
        P[i + 1] = P[i] + a[i];

    for (i = 0; i <= N; i++)
        printf("%ld%c", P[i], i < N ? ' ' : '\n');

    for (t = 0; t < 2; t++) {
        l = q[t][0];
        r = q[t][1];
        printf("sum of a[%d..%d] = %ld\n", l, r, P[r + 1] - P[l]);
    }
    return 0;
}
