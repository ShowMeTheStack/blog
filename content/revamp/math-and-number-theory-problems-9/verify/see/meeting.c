#include <stdio.h>

/* p[0..m-1] is sorted. The total distance from
   every p[i] to the middle one equals the gaps of
   the pairs (first, last), (second, second last)
   ... added up, because each pair adds the same
   amount for any target between its two ends. */
static int spread(const int p[], int m)
{
    int i, s = 0;
    for (i = 0; i < m / 2; i++)
        s += p[m - 1 - i] - p[i];
    return s;
}

/* g is an R x C grid stored row by row, 1 marks
   a friend's home. Smallest total walking (one
   step up, down, left or right at a time) for all
   friends to meet in one cell. pos is room for
   R * C numbers. */
int meeting_cost(const int g[], int R, int C,
                 int pos[])
{
    int r, c, m = 0, cost;
    for (r = 0; r < R; r++)
        for (c = 0; c < C; c++)
            if (g[r * C + c])
                pos[m++] = r;
    cost = spread(pos, m);
    m = 0;
    for (c = 0; c < C; c++)
        for (r = 0; r < R; r++)
            if (g[r * C + c])
                pos[m++] = c;
    return cost + spread(pos, m);
}

int main(void)
{
    int g[] = {
        0, 1, 0, 0, 0, 1, 0,
        0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 1, 0, 0, 0,
        1, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 1
    };
    int pos[35];
    printf("total walking: %d\n",
           meeting_cost(g, 5, 7, pos));
    return 0;
}
