#include <stdio.h>

#define MAXN 12   /* tasks 0..n-1 */
#define MAXM 40   /* pairs */

/* pre[k] = {a, b} means: task b must be done before
   task a. Returns 1 if some order does all n tasks
   without breaking a rule, 0 if the rules go in a
   circle. (Kahn: keep doing a task that waits for
   nothing.) */
int can_finish(int n, int m, int pre[][2])
{
    int head[MAXN], next[MAXM], to[MAXM];
    int wait[MAXN], queue[MAXN];
    int qh = 0, qt = 0, done = 0, i, k, u;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        wait[i] = 0;
    }
    for (k = 0; k < m; k++) {
        u = pre[k][1];
        to[k] = pre[k][0];
        next[k] = head[u];
        head[u] = k;
        wait[pre[k][0]]++;
    }
    for (i = 0; i < n; i++)
        if (wait[i] == 0)
            queue[qt++] = i;
    while (qh < qt) {
        u = queue[qh++];
        done++;
        for (k = head[u]; k != -1; k = next[k])
            if (--wait[to[k]] == 0)
                queue[qt++] = to[k];
    }
    return done == n;
}

int main(void)
{
    int pre[MAXM][2] = {
        {2, 5}, {0, 5}, {4, 2}, {4, 0}, {1, 4}, {3, 4}
    };
    printf("first rules: %d\n", can_finish(6, 6, pre));
    pre[6][0] = 4;
    pre[6][1] = 1;
    printf("with one more rule: %d\n", can_finish(6, 7, pre));
    return 0;
}
