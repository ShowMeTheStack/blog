#include <stdio.h>
#include <stdlib.h>

/* Tic-tac-toe on an n by n board. move(r, c, p)
   places player p (1 or 2) at row r, column c and
   returns p if that move completes a full row,
   column or diagonal, else 0. No cell is kept:
   one counter per row, per column and for the two
   diagonals; player 1 adds 1, player 2 subtracts
   1, so a counter at +n or -n is a win. */
typedef struct {
    int n;
    int *rows, *cols;
    int diag, anti;
} Game;

void game_init(Game *g, int n)
{
    int i;
    g->n = n;
    g->rows = (int *)malloc(n * sizeof(int));
    g->cols = (int *)malloc(n * sizeof(int));
    if (g->rows == NULL || g->cols == NULL)
        exit(1);
    for (i = 0; i < n; i++)
        g->rows[i] = g->cols[i] = 0;
    g->diag = g->anti = 0;
}

int game_move(Game *g, int r, int c, int p)
{
    int d = p == 1 ? 1 : -1, n = g->n;
    g->rows[r] += d;
    g->cols[c] += d;
    if (r == c)
        g->diag += d;
    if (r + c == n - 1)
        g->anti += d;
    if (abs(g->rows[r]) == n ||
        abs(g->cols[c]) == n ||
        abs(g->diag) == n || abs(g->anti) == n)
        return p;
    return 0;
}

void game_free(Game *g)
{
    free(g->rows);
    free(g->cols);
}

int main(void)
{
    Game g;
    game_init(&g, 3);
    printf("move(1,1,1) -> %d\n", game_move(&g, 1, 1, 1));
    printf("move(0,0,2) -> %d\n", game_move(&g, 0, 0, 2));
    printf("move(0,2,1) -> %d\n", game_move(&g, 0, 2, 1));
    printf("move(2,2,2) -> %d\n", game_move(&g, 2, 2, 2));
    printf("move(2,0,1) -> %d\n", game_move(&g, 2, 0, 1));
    game_free(&g);
    return 0;
}
