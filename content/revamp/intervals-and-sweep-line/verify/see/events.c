#include <stdio.h>
#include <stdlib.h>

#define MAXN 64

typedef struct {
    int start, end;
} Interval;

/* delta is +1 when a meeting starts, -1 at an end */
typedef struct {
    int time, delta;
} Event;

static int by_time(const void *p, const void *q)
{
    const Event *a = (const Event *)p;
    const Event *b = (const Event *)q;
    if (a->time != b->time)
        return (a->time > b->time)
             - (a->time < b->time);
    return a->delta - b->delta; /* tie: -1 first */
}

/* Meetings are half-open [start, end). Returns the
   largest number running at the same moment. */
int max_overlap(const Interval a[], int n)
{
    Event e[2 * MAXN];
    int i, active = 0, best = 0;
    for (i = 0; i < n; i++) {
        e[2 * i].time = a[i].start;
        e[2 * i].delta = 1;
        e[2 * i + 1].time = a[i].end;
        e[2 * i + 1].delta = -1;
    }
    qsort(e, 2 * n, sizeof e[0], by_time);
    for (i = 0; i < 2 * n; i++) {
        active += e[i].delta;
        if (active > best)
            best = active;
    }
    return best;
}

int main(void)
{
    Interval a[] = {{1, 5}, {2, 6}, {4, 8}, {6, 9}, {8, 10}};
    printf("most at once: %d\n", max_overlap(a, 5));
    return 0;
}
