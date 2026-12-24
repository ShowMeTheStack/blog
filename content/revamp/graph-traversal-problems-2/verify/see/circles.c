#include <stdio.h>

#define MAXN 12

/* Marks person i and everyone who can be reached
   from i through friendships. */
static void visit(int n, int m[][MAXN],
                  int seen[], int i)
{
    int j;
    seen[i] = 1;
    for (j = 0; j < n; j++)
        if (m[i][j] && !seen[j])
            visit(n, m, seen, j);
}

/* m[i][j] is 1 if persons i and j are friends
   (m[i][j] == m[j][i], m[i][i] == 1). Counts the
   separate circles: groups in which everybody is
   reachable from everybody through friends. */
int circles(int n, int m[][MAXN])
{
    int seen[MAXN], i, count = 0;
    for (i = 0; i < n; i++)
        seen[i] = 0;
    for (i = 0; i < n; i++)
        if (!seen[i]) {
            visit(n, m, seen, i);
            count++;
        }
    return count;
}

int main(void)
{
    int m[MAXN][MAXN] = {
        {1, 1, 0, 0, 0, 0},
        {1, 1, 0, 0, 1, 0},
        {0, 0, 1, 1, 0, 0},
        {0, 0, 1, 1, 0, 0},
        {0, 1, 0, 0, 1, 0},
        {0, 0, 0, 0, 0, 1}
    };
    printf("%d circles\n", circles(6, m));
    return 0;
}
