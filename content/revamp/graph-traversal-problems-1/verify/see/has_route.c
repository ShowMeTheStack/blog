/* has_route.c: is there a way to travel from junction a to junction b along two-way roads? Breadth-first search. */
#include <stdio.h>

#define MAXN 100
#define MAXM 400

/* has_route reads the m roads (eu[i], ev[i]); junctions are 0 .. n - 1 */
int has_route(int n, int m, const int *eu,
              const int *ev, int a, int b)
{
    int first[MAXN], nxt[2 * MAXM], to[2 * MAXM];
    int seen[MAXN], queue[MAXN];
    int head = 0, tail = 0, ne = 0, i, u, e;
    for (i = 0; i < n; i++) {
        first[i] = -1;
        seen[i] = 0;
    }
    for (i = 0; i < m; i++) {           /* a two-way road is two entries */
        to[ne] = ev[i];
        nxt[ne] = first[eu[i]];
        first[eu[i]] = ne++;
        to[ne] = eu[i];
        nxt[ne] = first[ev[i]];
        first[ev[i]] = ne++;
    }
    seen[a] = 1;
    queue[tail++] = a;
    while (head < tail) {
        u = queue[head++];
        if (u == b)
            return 1;
        for (e = first[u]; e != -1; e = nxt[e])
            if (!seen[to[e]]) {
                seen[to[e]] = 1;
                queue[tail++] = to[e];
            }
    }
    return 0;
}

int main(void)
{
    int eu[] = { 0, 1, 2, 2, 3, 4, 5, 6 };
    int ev[] = { 1, 2, 0, 3, 7, 5, 6, 4 };
    printf("from 0 to 7: %d\n", has_route(8, 8, eu, ev, 0, 7));
    printf("from 0 to 5: %d\n", has_route(8, 8, eu, ev, 0, 5));
    return 0;
}
