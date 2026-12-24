#include <stdio.h>

#define MAXC 10000                /* at most 100 x 100 cells */

/* direction k: dr[k], dc[k] is the step, ARROW[k] the arrow that points there */
static const int dr[] = {-1, 1, 0, 0};
static const int dc[] = {0, 0, -1, 1};
static const char ARROW[] = "^v<>";

/* g[r * n + c] is the arrow drawn in cell (r, c): '^' up, 'v' down, '<' left,
   '>' right. Walking where the arrow points is free; stepping to any other
   neighbour means changing that arrow, which costs 1. Returns the fewest
   changes on a route from (0, 0) to (m - 1, n - 1). */
int arrow_cost(const char g[], int m, int n)
{
    static int dist[MAXC], dq[2 * MAXC];
    int head = MAXC, tail = MAXC;
    int at, cur, r, c, k, nr, nc, w;
    for (at = 0; at < m * n; at++)
        dist[at] = m * n;
    dist[0] = 0;
    dq[tail++] = 0;
    while (head < tail) {
        cur = dq[head++];
        r = cur / n;
        c = cur % n;
        for (k = 0; k < 4; k++) {
            nr = r + dr[k];
            nc = c + dc[k];
            if (nr < 0 || nr >= m || nc < 0 || nc >= n)
                continue;
            at = nr * n + nc;
            w = g[cur] == ARROW[k] ? 0 : 1;
            if (dist[cur] + w < dist[at]) {
                dist[at] = dist[cur] + w;
                if (w == 0)
                    dq[--head] = at;
                else
                    dq[tail++] = at;
            }
        }
    }
    return dist[m * n - 1];
}

int main(void)
{
    const char *g = ">>^<"
                    "<v>^"
                    "^<>^";
    printf("fewest changes: %d\n", arrow_cost(g, 3, 4));
    return 0;
}
