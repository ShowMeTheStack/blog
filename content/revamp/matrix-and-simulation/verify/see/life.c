#include <stdio.h>

/* Each cell holds old + 2 * new: old = g % 2, new = g / 2. */
int alive_around(const int *g, int rows, int cols, int r, int c)
{
    int i, j, count = 0;
    for (i = r - 1; i <= r + 1; i++)
        for (j = c - 1; j <= c + 1; j++)
            if ((i != r || j != c) && i >= 0 && i < rows
                && j >= 0 && j < cols)
                count += g[i * cols + j] % 2;  /* the OLD state only */
    return count;
}

void encode(int *g, int rows, int cols)        /* pass 1 */
{
    int r, c, n, old, next;
    for (r = 0; r < rows; r++)
        for (c = 0; c < cols; c++) {
            n = alive_around(g, rows, cols, r, c);
            old = g[r * cols + c] % 2;
            next = old ? (n == 2 || n == 3) : (n == 3);
            g[r * cols + c] = old + 2 * next;  /* 0, 1, 2 or 3 */
        }
}

void decode(int *g, int rows, int cols)        /* pass 2 */
{
    int k;
    for (k = 0; k < rows * cols; k++)
        g[k] /= 2;                             /* keep the new state */
}

void show(const char *title, const int *g, int rows, int cols)
{
    int r, c;
    printf("%s\n", title);
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            printf(" %d", g[r * cols + c]);
        printf("\n");
    }
}

int main(void)
{
    int g[16] = {0, 1, 0, 0,
                 0, 1, 0, 0,
                 0, 1, 0, 0,
                 0, 0, 0, 0};
    show("generation 0:", g, 4, 4);
    encode(g, 4, 4);
    show("after pass 1 (old + 2 * new):", g, 4, 4);
    decode(g, 4, 4);
    show("generation 1:", g, 4, 4);
    encode(g, 4, 4);
    decode(g, 4, 4);
    show("generation 2:", g, 4, 4);
    return 0;
}
