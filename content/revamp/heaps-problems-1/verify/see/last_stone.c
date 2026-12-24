#include <stdio.h>

/* Max-heap kept in h[0..n-1]: the parent of i is
   (i - 1) / 2, the children are 2i + 1, 2i + 2. */
void sift_up(int h[], int i)
{
    int p, t;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p] >= h[i])
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

void sift_down(int h[], int n, int i)
{
    int c, t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n && h[c + 1] > h[c])
            c++;
        if (h[i] >= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* Smashes the two heaviest stones again and
   again; returns the last weight, or 0.
   The array a is used as the heap. */
int last_stone(int a[], int n)
{
    int m = 0, i, x, y;
    for (i = 0; i < n; i++) {
        a[m] = a[i];
        sift_up(a, m);
        m++;
    }
    while (m > 1) {
        x = a[0];
        a[0] = a[--m];
        sift_down(a, m, 0);
        y = a[0];
        a[0] = a[--m];
        sift_down(a, m, 0);
        if (x != y) {
            a[m] = x - y;
            sift_up(a, m);
            m++;
        }
    }
    return m == 1 ? a[0] : 0;
}

int main(void)
{
    int a[] = {6, 3, 9, 4, 7, 2};
    printf("last stone: %d\n", last_stone(a, 6));
    return 0;
}
