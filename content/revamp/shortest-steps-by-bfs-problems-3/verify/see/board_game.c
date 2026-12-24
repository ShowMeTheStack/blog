/* board_game.c: fewest turns to the last square of a board game with jumps (ladders up, snakes down), when you may
   choose any step from 1 to 6 each turn. BFS over the squares: every square is a vertex, every turn is an edge. */
#include <stdio.h>

#define MAXN 10
#define MAXC 10     /* columns of the board array, the same as MAXN */

/* square s (1 .. n*n) lies in row *r (0 = the TOP row) and
   column *c. The squares snake up from the bottom left:
   the bottom row left to right, the row above it right to
   left, and so on. */
static void square_to_cell(int n, int s, int *r, int *c)
{
    int from_bottom = (s - 1) / n;
    *r = n - 1 - from_bottom;
    *c = (s - 1) % n;
    if (from_bottom % 2 == 1)
        *c = n - 1 - *c;
}

/* board[r][c] is -1 for a plain square, or the square a
   jump takes you to when you land there (the first and the
   last square carry no jump). From square 1, each turn you
   move 1 to 6 squares forward (your choice), then take the
   jump of the square you land on, if it has one, once.
   Returns the fewest turns to stand on square n*n, or -1. */
int board_game(int n, int board[][MAXC])
{
    int turns[MAXN * MAXN + 1], queue[MAXN * MAXN + 1];
    int head = 0, tail = 0, last = n * n, s, t, k, r, c;
    for (s = 1; s <= last; s++)
        turns[s] = -1;
    turns[1] = 0;
    queue[tail++] = 1;
    while (head < tail) {
        s = queue[head++];
        if (s == last)
            return turns[s];
        for (k = 1; k <= 6 && s + k <= last; k++) {
            t = s + k;
            square_to_cell(n, t, &r, &c);
            if (board[r][c] != -1)
                t = board[r][c];    /* the jump */
            if (turns[t] == -1) {
                turns[t] = turns[s] + 1;
                queue[tail++] = t;
            }
        }
    }
    return -1;
}

int main(void)
{
    /* 4 x 4: squares 1..4 in the bottom row, 16 top left.
       Jumps: 2 -> 9 (ladder), 13 -> 5 and 15 -> 6 (snakes). */
    int c;
    int board[MAXN][MAXC] = {
        {-1,  6, -1,  5},
        {-1, -1, -1, -1},
        {-1, -1, -1, -1},
        {-1,  9, -1, -1}
    };
    printf("fewest turns to square 16: %d\n", board_game(4, board));
    /* now every square from 10 to 15 is a snake back to 1 */
    for (c = 1; c < 4; c++)
        board[0][c] = board[1][c] = 1;
    printf("with snakes on 10 to 15: %d\n", board_game(4, board));
    return 0;
}
