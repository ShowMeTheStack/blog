#include <stdio.h>

#define MAXN 12   /* rooms 0..n-1 */
#define MAXK 6    /* at most 6 keys lying in one room */

/* Room 0 is open, every other room is locked. keys[r]
   holds the nk[r] keys lying in room r, and key k
   opens room k. You start in room 0 and pick up every
   key you find. Can every room be opened? 1 or 0.
   pocket is a stack of the keys picked up but not
   used yet. */
int all_rooms(int n, int keys[][MAXK], int nk[])
{
    int open[MAXN], pocket[MAXN * MAXK];
    int top = 0, opened = 1, r, i;
    for (r = 0; r < n; r++)
        open[r] = 0;
    open[0] = 1;
    for (i = 0; i < nk[0]; i++)
        pocket[top++] = keys[0][i];
    while (top > 0) {
        r = pocket[--top];
        if (!open[r]) {
            open[r] = 1;
            opened++;
            for (i = 0; i < nk[r]; i++)
                pocket[top++] = keys[r][i];
        }
    }
    return opened == n;
}

int main(void)
{
    /* first house: 5 rooms */
    int keys[MAXN][MAXK] = {{1, 3}, {2}, {0}, {4, 1}, {0}};
    int nk[MAXN] = {2, 1, 0, 2, 0};
    /* second house: 6 rooms */
    int keys2[MAXN][MAXK] = {{2}, {3, 4}, {5}, {0}, {1}, {0}};
    int nk2[MAXN] = {1, 2, 1, 0, 1, 1};
    printf("first house: %d\n", all_rooms(5, keys, nk));
    printf("second house: %d\n", all_rooms(6, keys2, nk2));
    return 0;
}
