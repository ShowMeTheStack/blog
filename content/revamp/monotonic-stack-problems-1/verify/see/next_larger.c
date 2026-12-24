#include <stdio.h>

#define MAXV 1000
#define MAXN 1000   /* n different values from 0 to 999: n is at most 1000 */

/* a has n distinct values, each in 0..MAXV-1; every q[k] is one of them.
   out[k] is the first value to the right of q[k] in a that is larger than
   q[k], or -1 if there is none. */
void next_larger(const int a[], int n,
                 const int q[], int m,
                 int out[])
{
    int nxt[MAXV];
    int st[MAXN];
    int top = 0, i, k;
    for (i = 0; i < n; i++)
        nxt[a[i]] = -1;
    for (i = 0; i < n; i++) {
        while (top > 0 && st[top - 1] < a[i])
            nxt[st[--top]] = a[i];
        st[top++] = a[i];
    }
    for (k = 0; k < m; k++)
        out[k] = nxt[q[k]];
}

int main(void)
{
    int a[] = {6, 2, 9, 4, 7, 3, 8};
    int q[] = {4, 6, 3, 9};
    int out[4], k;
    next_larger(a, 7, q, 4, out);
    for (k = 0; k < 4; k++)
        printf("after %d comes larger %d\n", q[k], out[k]);
    return 0;
}
