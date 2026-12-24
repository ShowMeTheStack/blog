#include <stdio.h>
#include <stdlib.h>

#define MAXR 128   /* rooms at most */

struct item {
    long key;      /* what the heap orders by */
    int id;        /* room; smaller id wins a tie */
};

struct heap {
    struct item a[MAXR];
    int n;
};

/* 1 if x must come out before y: smaller key,
   and on an equal key the smaller id */
static int before(struct item x, struct item y)
{
    return x.key < y.key
        || (x.key == y.key && x.id < y.id);
}

static void swap(struct item *x, struct item *y)
{
    struct item t = *x;
    *x = *y;
    *y = t;
}

/* min-heap push: the new item sits in the next
   leaf and rises while it beats its parent */
static void push(struct heap *h, struct item v)
{
    struct item *a = h->a;
    int i = h->n++;
    a[i] = v;
    while (i > 0) {
        int p = (i - 1) / 2;
        if (!before(a[i], a[p]))
            break;
        swap(&a[i], &a[p]);
        i = p;
    }
}

/* min-heap pop: the last item moves to the root
   and sinks below its smaller child */
static struct item pop(struct heap *h)
{
    struct item *a = h->a;
    struct item top = a[0];
    int i = 0, c, n = --h->n;
    a[0] = a[n];
    while (2 * i + 1 < n) {
        c = 2 * i + 1;
        if (c + 1 < n && before(a[c + 1], a[c]))
            c++;
        if (!before(a[c], a[i]))
            break;
        swap(&a[i], &a[c]);
        i = c;
    }
    return top;
}

static int by_start(const void *x, const void *y)
{
    const int *p = (const int *)x;
    const int *q = (const int *)y;
    return (p[0] > q[0]) - (p[0] < q[0]);
}

/* m[i][0] = start, m[i][1] = end of meeting i;
   the array is sorted by start in place. Rooms
   0..n-1. cnt[r] = meetings held in room r.
   Returns the room with most meetings, the
   lowest number on a tie. */
int busiest_room(int m[][2], int nm, int n,
                 int cnt[])
{
    struct heap fr, bz;   /* free, busy rooms */
    struct item it;
    int i, best = 0;
    long s, e;

    qsort(m, (size_t)nm, sizeof m[0], by_start);
    fr.n = bz.n = 0;
    for (i = 0; i < n; i++) {
        it.key = i;
        it.id = i;
        push(&fr, it);    /* free: key = room */
        cnt[i] = 0;
    }
    for (i = 0; i < nm; i++) {
        s = m[i][0];
        e = m[i][1];
        while (bz.n > 0 && bz.a[0].key <= s) {
            it = pop(&bz);    /* ended, free again */
            it.key = it.id;
            push(&fr, it);
        }
        if (fr.n > 0) {
            it = pop(&fr);    /* lowest free room */
            it.key = e;
        } else {
            it = pop(&bz);    /* the first to end */
            it.key += e - s;  /* same length */
        }
        push(&bz, it);    /* busy: key = end */
        cnt[it.id]++;
    }
    for (i = 1; i < n; i++)
        if (cnt[i] > cnt[best])
            best = i;
    return best;
}

int main(void)
{
    int m[7][2] = {{3, 4}, {0, 10}, {12, 13}, {6, 8},
                   {1, 5}, {4, 9}, {2, 7}};
    int cnt[3], r, best;

    best = busiest_room(m, 7, 3, cnt);
    printf("meetings per room:");
    for (r = 0; r < 3; r++)
        printf(" %d", cnt[r]);
    printf("\nbusiest room: %d\n", best);
    return 0;
}
