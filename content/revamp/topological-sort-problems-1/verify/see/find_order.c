#include <stdio.h>

#define MAXN 12   /* tasks 0..n-1 */
#define MAXM 40   /* pairs */

static int head[MAXN], next[MAXM], to[MAXM];
static int state[MAXN];   /* 0 new, 1 on the path now, 2 finished */
static int ord[MAXN], pos;

/* Visits everything that depends on u, then puts u
   into ord from the back. Returns 0 if it finds a
   task that is on the path now (a circle). */
static int dfs(int u)
{
    int k;
    state[u] = 1;
    for (k = head[u]; k != -1; k = next[k]) {
        if (state[to[k]] == 1)
            return 0;
        if (state[to[k]] == 0 && !dfs(to[k]))
            return 0;
    }
    state[u] = 2;
    ord[--pos] = u;
    return 1;
}

/* pre[k] = {a, b} means: task b must be done before
   task a. If the rules can be kept, stores an order
   of all n tasks in order[] and returns 1, else
   returns 0. */
int find_order(int n, int m, int pre[][2],
               int order[])
{
    int i, k;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        state[i] = 0;
    }
    for (k = 0; k < m; k++) {
        to[k] = pre[k][0];
        next[k] = head[pre[k][1]];
        head[pre[k][1]] = k;
    }
    pos = n;
    for (i = 0; i < n; i++)
        if (state[i] == 0 && !dfs(i))
            return 0;
    for (i = 0; i < n; i++)
        order[i] = ord[i];
    return 1;
}

int main(void)
{
    int pre[MAXM][2] = {
        {2, 5}, {0, 5}, {4, 2}, {4, 0}, {1, 4}, {3, 4}
    };
    int order[MAXN], i;
    if (find_order(6, 6, pre, order)) {
        for (i = 0; i < 6; i++)
            printf("%d ", order[i]);
        printf("\n");
    } else
        printf("no order\n");
    pre[6][0] = 4;
    pre[6][1] = 1;
    if (find_order(6, 7, pre, order)) {
        for (i = 0; i < 6; i++)
            printf("%d ", order[i]);
        printf("\n");
    } else
        printf("no order\n");
    return 0;
}
