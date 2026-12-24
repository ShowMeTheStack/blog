#include <stdio.h>

#define MAXR 16   /* buses */
#define MAXS 64   /* stop numbers are 0 .. MAXS-1 */
#define MAXL 16   /* stops on one route */

/* route[r][0..len[r]-1]: the stops of bus r, which goes
   round them for ever. You stand at stop src with no bus
   and want to be at stop dst. Returns the fewest buses
   you must board, 0 when src == dst, -1 when dst cannot
   be reached. */
int fewest_buses(int route[][MAXL], int len[], int n,
                 int src, int dst)
{
    static int at[MAXS][MAXR]; /* bus r stops at s */
    int rides[MAXS], taken[MAXR], q[MAXS];
    int head = 0, tail = 0, r, i, s, u;
    if (src == dst)
        return 0;
    for (s = 0; s < MAXS; s++) {
        rides[s] = -1;
        for (r = 0; r < n; r++)
            at[s][r] = 0;
    }
    for (r = 0; r < n; r++) {
        taken[r] = 0;
        for (i = 0; i < len[r]; i++)
            at[route[r][i]][r] = 1;
    }
    rides[src] = 0;
    q[tail++] = src;
    while (head < tail) {
        u = q[head++];
        for (r = 0; r < n; r++) {
            if (!at[u][r] || taken[r])
                continue;
            taken[r] = 1;
            for (i = 0; i < len[r]; i++) {
                s = route[r][i];
                if (rides[s] >= 0)
                    continue;
                rides[s] = rides[u] + 1;
                if (s == dst)
                    return rides[s];
                q[tail++] = s;
            }
        }
    }
    return -1;
}

int main(void)
{
    int route[MAXR][MAXL] = {
        {1, 2, 3}, {3, 4, 5}, {5, 8, 9},
        {2, 6}, {6, 7, 10}, {10, 9}
    };
    int len[MAXR] = {3, 3, 3, 2, 3, 2};
    printf("stop 1 to stop 9: %d buses\n",
           fewest_buses(route, len, 6, 1, 9));
    printf("stop 1 to stop 11: %d buses\n",
           fewest_buses(route, len, 6, 1, 11));
    printf("stop 4 to stop 4: %d buses\n",
           fewest_buses(route, len, 6, 4, 4));
    return 0;
}
