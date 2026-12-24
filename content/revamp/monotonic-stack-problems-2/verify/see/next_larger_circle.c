#include <stdio.h>

#define MAXN 100

/* a[0..n-1] is read as a circle: after a[n-1] comes a[0].
   out[i] is the position of the first value strictly larger
   than a[i] when walking right from i (wrapping around), or
   -1 if no value in the array is larger. The stack holds the
   positions still waiting; their values never rise from the
   bottom to the top. */
void next_larger_circle(const int a[], int n,
                        int out[])
{
    int st[MAXN];
    int top = 0, i, j;
    for (i = 0; i < n; i++)
        out[i] = -1;
    for (i = 0; i < 2 * n; i++) {
        j = i % n;  /* the value seen now */
        while (top > 0 && a[st[top - 1]] < a[j])
            out[st[--top]] = j;
        if (i < n)  /* push in round 1 only */
            st[top++] = j;
    }
}

int main(void)
{
    int a[] = {4, 7, 2, 5, 3};
    int out[5], i;
    next_larger_circle(a, 5, out);
    for (i = 0; i < 5; i++) {
        if (out[i] < 0)
            printf("%d: none\n", a[i]);
        else
            printf("%d: %d at position %d\n",
                   a[i], a[out[i]], out[i]);
    }
    return 0;
}
