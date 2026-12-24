#include <stdio.h>

#define MAXN 12   /* people 1..n */
#define MAXM 30   /* dislike pairs; each gives 2 arrows */

static int head[MAXN + 1], nxt[2 * MAXM], to[2 * MAXM];
static int group[MAXN + 1];   /* -1 none yet, else 0 or 1 */

static void arrow(int a, int b, int k)
{
    to[k] = b;
    nxt[k] = head[a];
    head[a] = k;
}

/* DFS: p goes into group g, everyone p dislikes into
   group 1 - g, and so on. Returns 0 on a clash. */
static int paint(int p, int g)
{
    int k;
    group[p] = g;
    for (k = head[p]; k != -1; k = nxt[k]) {
        if (group[to[k]] == g)
            return 0;
        if (group[to[k]] == -1 &&
            !paint(to[k], 1 - g))
            return 0;
    }
    return 1;
}

/* dis[k] = {a, b}: persons a and b dislike each other.
   Can the n people be split into 2 groups so that
   nobody shares a group with a person they dislike?
   Fills grp[1..n] with 0 or 1 and returns 1, or
   returns 0 when no such split exists. */
int two_groups(int n, int m, int dis[][2], int grp[])
{
    int p, k;
    for (p = 1; p <= n; p++) {
        head[p] = -1;
        group[p] = -1;
    }
    for (k = 0; k < m; k++) {
        arrow(dis[k][0], dis[k][1], 2 * k);
        arrow(dis[k][1], dis[k][0], 2 * k + 1);
    }
    for (p = 1; p <= n; p++)
        if (group[p] == -1 && !paint(p, 0))
            return 0;
    for (p = 1; p <= n; p++)
        grp[p] = group[p];
    return 1;
}

static void report(int n, int m, int dis[][2])
{
    int grp[MAXN + 1], p, g;
    if (!two_groups(n, m, dis, grp)) {
        printf("not possible\n");
        return;
    }
    for (g = 0; g < 2; g++) {
        printf("group %d:", g);
        for (p = 1; p <= n; p++)
            if (grp[p] == g)
                printf(" %d", p);
        printf(g == 0 ? ", " : "\n");
    }
}

int main(void)
{
    int dis[MAXM][2] = {
        {1, 2}, {1, 3}, {2, 4}, {4, 5}, {3, 6}, {5, 6}
    };
    int ring[MAXM][2] = {
        {1, 2}, {2, 3}, {3, 4}, {4, 5}, {5, 1}
    };
    printf("6 people: ");
    report(6, 6, dis);
    printf("5 people in a ring: ");
    report(5, 5, ring);
    return 0;
}
