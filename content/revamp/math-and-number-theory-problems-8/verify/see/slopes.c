#include <stdio.h>
#include <stdlib.h>

#define MAXP 300

struct dir {
    int dx, dy;
};

static int gcd(int a, int b)
{
    while (b != 0) {
        int r = a % b;
        a = b;
        b = r;
    }
    return a;
}

/* shrink (dx, dy) by their gcd and give it
   one sign, so equal slopes look identical */
static void reduce(int *dx, int *dy)
{
    int g = gcd(abs(*dx), abs(*dy));
    *dx /= g;
    *dy /= g;
    if (*dx < 0 || (*dx == 0 && *dy < 0)) {
        *dx = -*dx;
        *dy = -*dy;
    }
}

static int cmp_dir(const void *p, const void *q)
{
    const struct dir *u = (const struct dir *)p;
    const struct dir *v = (const struct dir *)q;
    if (u->dx != v->dx)
        return u->dx < v->dx ? -1 : 1;
    if (u->dy != v->dy)
        return u->dy < v->dy ? -1 : 1;
    return 0;
}

/* How many of the n points (x[i], y[i]) lie
   on one straight line, at most? n <= MAXP and
   every coordinate is within 10000 in size. */
int most_on_line(const int x[], const int y[],
                 int n)
{
    struct dir d[MAXP];
    int i, j, k, m, run, same, best = 0;
    for (i = 0; i < n; i++) {
        m = 0;
        same = 1;
        for (j = i + 1; j < n; j++) {
            struct dir t;
            t.dx = x[j] - x[i];
            t.dy = y[j] - y[i];
            if (t.dx == 0 && t.dy == 0) {
                same++;
                continue;
            }
            reduce(&t.dx, &t.dy);
            d[m++] = t;
        }
        qsort(d, (size_t)m, sizeof d[0], cmp_dir);
        if (same > best)
            best = same;
        run = 0;
        for (k = 0; k < m; k++) {
            if (k > 0 && cmp_dir(&d[k - 1], &d[k]) == 0)
                run++;
            else
                run = 1;
            if (same + run > best)
                best = same + run;
        }
    }
    return best;
}

int main(void)
{
    int x[] = {1, 3, 5, 7, 2, 4, 6};
    int y[] = {1, 2, 3, 4, 5, 1, 6};
    printf("most on one line: %d\n",
           most_on_line(x, y, 7));
    return 0;
}
