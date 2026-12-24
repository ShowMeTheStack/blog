#include <stdio.h>

#define K 8          /* at most K lists */

/* one heap entry: the front of one list */
struct ent {
    int val;         /* the value at the front */
    int li;          /* which list it came from */
    int pos;         /* its position in that list */
};

/* a min-heap of list fronts, ordered by val */
static struct ent h[K];
static int hn;

void push(struct ent e)
{
    int i = hn++, p;
    struct ent t;
    h[i] = e;
    while (i > 0) {
        p = (i - 1) / 2;
        if (h[p].val <= h[i].val)
            break;
        t = h[p];
        h[p] = h[i];
        h[i] = t;
        i = p;
    }
}

struct ent pop(void)
{
    struct ent top = h[0], t;
    int i = 0, c;
    h[0] = h[--hn];
    for (;;) {
        c = 2 * i + 1;
        if (c >= hn)
            break;
        if (c + 1 < hn && h[c + 1].val < h[c].val)
            c++;
        if (h[i].val <= h[c].val)
            break;
        t = h[i];
        h[i] = h[c];
        h[c] = t;
        i = c;
    }
    return top;
}

/* The shortest range [*lo, *hi] that holds at
   least one value of every sorted list; among
   equal lengths the smaller lo. Returns 0 when
   a list is empty (no range exists). */
int small_range(int *lists[], const int len[],
                int k, int *lo, int *hi)
{
    struct ent e;
    int mx = 0, j, best = -1;
    hn = 0;
    for (j = 0; j < k; j++) {
        if (len[j] == 0)
            return 0;
        e.val = lists[j][0];
        e.li = j;
        e.pos = 0;
        push(e);
        if (j == 0 || e.val > mx)
            mx = e.val;
    }
    for (;;) {
        e = pop();
        if (best < 0 || mx - e.val < best) {
            best = mx - e.val;
            *lo = e.val;
            *hi = mx;
        }
        if (e.pos + 1 == len[e.li])
            return 1;
        e.pos++;
        e.val = lists[e.li][e.pos];
        push(e);
        if (e.val > mx)
            mx = e.val;
    }
}

int main(void)
{
    int a[] = {1, 10, 25, 27};
    int b[] = {5, 12, 24, 30};
    int c[] = {8, 11, 26, 29};
    int *lists[3];
    int len[3] = {4, 4, 4};
    int lo, hi;
    lists[0] = a;
    lists[1] = b;
    lists[2] = c;
    if (small_range(lists, len, 3, &lo, &hi))
        printf("smallest range [%d, %d]\n", lo, hi);
    else
        printf("no range\n");
    return 0;
}
