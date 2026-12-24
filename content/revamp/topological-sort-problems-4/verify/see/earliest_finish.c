/* earliest_finish.c: n tasks 0..n-1, dur[i] days each, rules {a, b} = b can
   start only after a has finished, any number of tasks in parallel. The
   earliest day on which everything is done: Kahn's order with the earliest
   start and finish of every task (the longest path in the DAG). */
#include <stdio.h>

#define MAXV 64
#define MAXE 256

/* arrows in three arrays: head[u] = first arrow out of
   u, nxt[e] = next arrow of the same task, to[e] = the
   task it points to. indeg[v] = rules still waiting */
int head[MAXV], nxt[MAXE], to[MAXE];
int indeg[MAXV], start[MAXV], finish[MAXV];
int queue[MAXV];

/* returns the earliest finish of everything, -1 if the
   rules go round in a circle */
int earliest_finish(int n, const int dur[], int k,
                    int rules[][2])
{
    int i, u, v, e, front = 0, rear = 0, best = 0;
    for (i = 0; i < n; i++) {
        head[i] = -1;
        indeg[i] = 0;
        start[i] = 0;
    }
    for (e = 0; e < k; e++) {
        u = rules[e][0];
        v = rules[e][1];
        to[e] = v;
        nxt[e] = head[u];
        head[u] = e;
        indeg[v]++;
    }
    for (i = 0; i < n; i++)
        if (indeg[i] == 0)
            queue[rear++] = i;
    while (front < rear) {
        u = queue[front++];
        finish[u] = start[u] + dur[u];
        if (finish[u] > best)
            best = finish[u];
        for (e = head[u]; e != -1; e = nxt[e]) {
            v = to[e];
            if (finish[u] > start[v])
                start[v] = finish[u];
            if (--indeg[v] == 0)
                queue[rear++] = v;
        }
    }
    return front == n ? best : -1;
}

static void show(const char *name, int n, const int dur[], int k, int rules[][2])
{
    int i, best = earliest_finish(n, dur, k, rules);
    printf("%s: %d tasks, %d rules", name, n, k);
    if (best < 0) {
        printf(": impossible, the rules go round in a circle\n");
        return;
    }
    printf(", everything done on day %d\n  start: ", best);
    for (i = 0; i < n; i++)
        printf(" %d", start[i]);
    printf("\n  finish:");
    for (i = 0; i < n; i++)
        printf(" %d", finish[i]);
    printf("\n");
}

int main(void)
{
    int dur[5] = {3, 2, 5, 4, 1};
    int rules[5][2] = {{0, 2}, {1, 2}, {2, 4}, {1, 3}, {3, 4}};
    int loop[3][2] = {{0, 1}, {1, 2}, {2, 0}};
    int alone[3] = {4, 7, 2};
    show("the example", 5, dur, 5, rules);
    show("no rules", 3, alone, 0, rules);
    show("a circle", 3, alone, 3, loop);
    return 0;
}
