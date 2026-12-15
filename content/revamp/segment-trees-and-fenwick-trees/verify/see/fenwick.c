#include <stdio.h>

#define N 8

long tree[N + 1];   /* tree[1..N]; a[p] lives at index p + 1 */

void add(int p, long v) {           /* a[p] += v */
    int i;
    for (i = p + 1; i <= N; i += i & -i)
        tree[i] += v;
}

long prefix(int k) {                /* a[0] + ... + a[k-1] */
    long s = 0;
    int i;
    for (i = k; i > 0; i -= i & -i)
        s += tree[i];
    return s;
}

int main(void) {
    int a[N] = {5, 3, 6, 1, 2, 7, 4, 8};
    int p, i;
    for (p = 0; p < N; p++)
        add(p, a[p]);
    for (i = 1; i <= N; i++)
        printf("%ld%c", tree[i], i < N ? ' ' : '\n');
    printf("sum of a[2..6] = %ld\n", prefix(7) - prefix(2));
    add(3, 4);                      /* a[3] goes from 1 to 5 */
    printf("after a[3] += 4: %ld\n", prefix(7) - prefix(2));
    return 0;
}
