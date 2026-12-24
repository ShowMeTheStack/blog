#include <stdio.h>
#include <stdlib.h>

#define MAXP 64      /* at most MAXP projects */

struct proj {
    int cap;         /* capital needed to start it */
    int gain;        /* profit it adds when done */
};

static int by_cap(const void *x, const void *y)
{
    const struct proj *a = x;
    const struct proj *b = y;
    return (a->cap > b->cap) - (a->cap < b->cap);
}

/* a max-heap of the profits we can afford now */
static int h[MAXP];
static int hn;

void push(int x)
{
    int i = hn++, p, t;
    h[i] = x;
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

int pop(void)
{
    int top = h[0], i = 0, c, t;
    h[0] = h[--hn];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hn)
            break;
        if (c + 1 < hn && h[c + 1] > h[c])
            c++;
        if (h[i] >= h[c])
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

/* The largest capital reachable with at most k
   projects, starting with capital w. Sorts p by
   cap; i walks the sorted projects once. */
int best_capital(struct proj p[], int n,
                 int k, int w)
{
    int i = 0, done;
    qsort(p, (size_t)n, sizeof p[0], by_cap);
    hn = 0;
    for (done = 0; done < k; done++) {
        while (i < n && p[i].cap <= w)
            push(p[i++].gain);
        if (hn == 0)
            break;
        w += pop();
    }
    return w;
}

int main(void)
{
    struct proj p[7] = {{4, 6}, {1, 3}, {7, 9},
                        {2, 2}, {30, 50}, {5, 4},
                        {3, 1}};
    printf("start 2, at most 3 projects: final %d\n",
           best_capital(p, 7, 3, 2));
    return 0;
}
