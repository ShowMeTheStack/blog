#include <stdio.h>

struct point {
    int x;
    int y;
};

/* squared distance: no sqrt needed */
int d2(struct point p)
{
    return p.x * p.x + p.y * p.y;
}

/* Max-heap by d2: the farthest kept point
   is the root. */
void sift_up(struct point h[], int i)
{
    int p;
    struct point t;
    while (i > 0) {
        p = (i - 1) / 2;
        if (d2(h[p]) >= d2(h[i]))
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

void sift_down(struct point h[],
               int n, int i)
{
    int c;
    struct point t;
    for (;;) {
        c = 2 * i + 1;
        if (c >= n)
            break;
        if (c + 1 < n &&
            d2(h[c + 1]) > d2(h[c]))
            c++;
        if (d2(h[i]) >= d2(h[c]))
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
}

/* Puts the k points nearest the origin into
   out[0..k-1], nearest first. 1 <= k <= n. */
void k_closest(const struct point p[],
               int n, int k,
               struct point out[])
{
    int m = 0, i;
    struct point t;
    for (i = 0; i < n; i++) {
        if (m < k) {
            out[m] = p[i];
            sift_up(out, m);
            m++;
        } else if (d2(p[i]) < d2(out[0])) {
            out[0] = p[i];
            sift_down(out, m, 0);
        }
    }
    while (m > 1) {
        m--;
        t = out[0];
        out[0] = out[m];
        out[m] = t;
        sift_down(out, m, 0);
    }
}

int main(void)
{
    struct point p[] = {{3, 3}, {5, -1}, {-2, 4}, {1, 1},
                        {6, 0}, {-1, 2}, {2, -2}};
    struct point out[3];
    int i;
    k_closest(p, 7, 3, out);
    for (i = 0; i < 3; i++)
        printf("(%d, %d) distance squared %d\n",
               out[i].x, out[i].y, d2(out[i]));
    return 0;
}
