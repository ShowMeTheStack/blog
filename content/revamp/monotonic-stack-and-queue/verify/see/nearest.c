#include <stdio.h>

#define MAXN 16

/* One left-to-right pass. An index is popped as soon as a later value beats
   it, where "beats" means larger (greater = 1) or smaller (greater = 0). */
void nearest(const int a[], int n, int greater, int left[], int right[])
{
    int st[MAXN];
    int top = -1;
    int i;
    for (i = 0; i < n; i++) {
        while (top >= 0 && (greater ? a[i] > a[st[top]] : a[i] < a[st[top]]))
            right[st[top--]] = i;        /* a[i] answers every index it beats */
        left[i] = top >= 0 ? st[top] : -1;   /* the survivor below i */
        st[++top] = i;
    }
    while (top >= 0)
        right[st[top--]] = n;            /* nothing after them beats them */
}

static void show(int x, int none)
{
    if (x == none) printf("%7s", "-"); else printf("%7d", x);
}

int main(void)
{
    int a[7] = {3, 7, 4, 2, 5, 1, 6};
    int n = 7;
    int gl[MAXN], gr[MAXN], sl[MAXN], sr[MAXN];
    int i;
    nearest(a, n, 1, gl, gr);
    nearest(a, n, 0, sl, sr);
    printf(" i  a[i] prev>=  next> prev<=  next<\n");
    for (i = 0; i < n; i++) {
        printf("%2d  %4d", i, a[i]);
        show(gl[i], -1); show(gr[i], n); show(sl[i], -1); show(sr[i], n);
        printf("\n");
    }
    return 0;
}
