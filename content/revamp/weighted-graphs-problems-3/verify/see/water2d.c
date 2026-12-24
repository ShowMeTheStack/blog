/* water2d.c: rain water held on a grid of heights. Water can only leave over the border,
   so the lowest cell of the wall is handled first, with a min-heap (the idea of Dijkstra). */
#include <stdio.h>

#define MAXC 40000                 /* at most 200 x 200 cells */

struct cell { int key; int at; };  /* key = water surface over the cell, at = row * n + col */

static struct cell heap[MAXC];
static int hn;

static void push(int key, int at)
{
    int i = hn++, p;
    while (i > 0) {
        p = (i - 1) / 2;
        if (heap[p].key <= key)
            break;
        heap[i] = heap[p];
        i = p;
    }
    heap[i].key = key;
    heap[i].at = at;
}

static struct cell pop(void)
{
    struct cell top = heap[0], last = heap[--hn];
    int i = 0, c;
    while ((c = 2 * i + 1) < hn) {
        if (c + 1 < hn && heap[c + 1].key < heap[c].key)
            c++;
        if (heap[c].key >= last.key)
            break;
        heap[i] = heap[c];
        i = c;
    }
    heap[i] = last;
    return top;
}

/* h[r * n + c] = height of cell (r, c). Returns the total water held. */
long trapped_water(const int h[], int m, int n)
{
    static int seen[MAXC];
    static const int dr[] = {-1, 1, 0, 0};
    static const int dc[] = {0, 0, -1, 1};
    struct cell cur;
    long water = 0;
    int at, r, c, k, nr, nc;
    hn = 0;
    for (at = 0; at < m * n; at++) {
        r = at / n;
        c = at % n;
        seen[at] = r == 0 || r == m - 1
                || c == 0 || c == n - 1;
        if (seen[at])            /* the border */
            push(h[at], at);
    }
    while (hn > 0) {
        cur = pop();             /* lowest wall */
        r = cur.at / n;
        c = cur.at % n;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= m || nc < 0 || nc >= n)
                continue;
            at = nr * n + nc;
            if (seen[at])
                continue;
            seen[at] = 1;
            if (h[at] < cur.key)
                water += cur.key - h[at];
            push(h[at] > cur.key ? h[at] : cur.key, at);
        }
    }
    return water;
}

int main(void)
{
    int h[] = {4, 4, 4, 4, 4,
               4, 1, 4, 2, 3,
               4, 1, 4, 1, 4,
               4, 4, 4, 4, 4};
    printf("water held: %ld\n", trapped_water(h, 4, 5));
    return 0;
}
