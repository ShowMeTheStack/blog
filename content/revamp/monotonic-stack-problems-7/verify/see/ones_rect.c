#include <stdio.h>

#define MAXN 100

/* The previous episode's function, unchanged: the largest
   rectangle under bars of heights h[0..n-1]. */
int hist_rect(const int h[], int n)
{
    int st[MAXN + 1];
    int top = 0, i, best = 0;
    for (i = 0; i <= n; i++) {
        int cur = i < n ? h[i] : 0;
        while (top > 0 && h[st[top - 1]] >= cur) {
            int k = st[--top];
            int left = top > 0 ? st[top - 1] : -1;
            int area = h[k] * (i - left - 1);
            if (area > best)
                best = area;
        }
        st[top++] = i;
    }
    return best;
}

/* g[r] is a string of '0' and '1' of length cols; rows
   rows. Returns the area of the largest rectangle made
   of ones only. Row by row: h[c] counts the ones stacked
   on top of each other in column c that end at this row,
   so the row is the floor of a bar chart, and the best
   rectangle of ones whose bottom is this row is the
   largest rectangle under those bars. */
int ones_rect(const char *g[], int rows, int cols)
{
    int h[MAXN];
    int r, c, area, best = 0;
    for (c = 0; c < cols; c++)
        h[c] = 0;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            h[c] = g[r][c] == '1' ? h[c] + 1 : 0;
        area = hist_rect(h, cols);
        if (area > best)
            best = area;
    }
    return best;
}

int main(void)
{
    const char *g[] = {"10101", "11110", "01111", "11110"};
    printf("largest rectangle of ones: %d\n", ones_rect(g, 4, 5));
    return 0;
}
