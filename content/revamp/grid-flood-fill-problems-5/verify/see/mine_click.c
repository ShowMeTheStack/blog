#include <stdio.h>

#define MAXR 10
#define MAXC 10

static const int dr[8] = {-1, -1, -1, 0, 0, 1, 1, 1};
static const int dc[8] = {-1, 0, 1, -1, 1, -1, 0, 1};

/* Counts the mines 'M' in the 8 cells at (r, c). */
static int mines_around(int rows, int cols,
                        char g[][MAXC], int r, int c)
{
    int d, nr, nc, n = 0;
    for (d = 0; d < 8; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols
            && g[nr][nc] == 'M')
            n++;
    }
    return n;
}

/* Reveals the hidden cell (r, c): a digit when mines
   touch it, otherwise 'B' and its 8 neighbours. */
static void reveal(int rows, int cols,
                   char g[][MAXC], int r, int c)
{
    int d, nr, nc, n;
    if (g[r][c] != 'E')
        return;
    n = mines_around(rows, cols, g, r, c);
    if (n > 0) {
        g[r][c] = (char)('0' + n);
        return;
    }
    g[r][c] = 'B';
    for (d = 0; d < 8; d++) {
        nr = r + dr[d];
        nc = c + dc[d];
        if (nr >= 0 && nr < rows
            && nc >= 0 && nc < cols)
            reveal(rows, cols, g, nr, nc);
    }
}

/* One click at (r, c) on a board of 'E' (hidden,
   empty) and 'M' (hidden mine). A mine becomes 'X':
   game over. A hidden empty cell is revealed. */
void click(int rows, int cols, char g[][MAXC],
           int r, int c)
{
    if (g[r][c] == 'M')
        g[r][c] = 'X';
    else
        reveal(rows, cols, g, r, c);
}

static void show(int rows, int cols, char g[][MAXC])
{
    int r, c;
    for (r = 0; r < rows; r++) {
        for (c = 0; c < cols; c++)
            printf("%c ", g[r][c]);
        printf("\n");
    }
}

int main(void)
{
    char g[MAXR][MAXC] = {
        {'E', 'E', 'E', 'E', 'E'},
        {'E', 'E', 'M', 'E', 'E'},
        {'E', 'E', 'E', 'E', 'E'},
        {'E', 'E', 'E', 'E', 'M'}
    };
    printf("before the click\n");
    show(4, 5, g);
    click(4, 5, g, 0, 0);
    printf("after click(0, 0)\n");
    show(4, 5, g);
    return 0;
}
