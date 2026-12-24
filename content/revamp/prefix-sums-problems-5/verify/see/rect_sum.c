#include <stdio.h>

#define MAXC 8

/* S[i][j] = sum of every cell above row i and left of
   column j. S has R + 1 rows and C + 1 columns;
   row 0 and column 0 are the empty sums, 0. */
void rs2_build(int g[][MAXC], int R, int C,
               long S[][MAXC + 1])
{
    int i, j;
    for (j = 0; j <= C; j++)
        S[0][j] = 0;
    for (i = 0; i < R; i++) {
        S[i + 1][0] = 0;
        for (j = 0; j < C; j++)
            S[i + 1][j + 1] = g[i][j] + S[i][j + 1]
                + S[i + 1][j] - S[i][j];
    }
}

/* Sum of rows r1..r2, columns c1..c2, ends included. */
long rs2_query(long S[][MAXC + 1], int r1, int c1,
               int r2, int c2)
{
    return S[r2 + 1][c2 + 1] - S[r1][c2 + 1]
        - S[r2 + 1][c1] + S[r1][c1];
}

int main(void)
{
    int g[3][MAXC] = {{2, 1, 4, 3}, {5, 0, 2, 6}, {1, 3, 7, 2}};
    long S[4][MAXC + 1];
    int q[3][4] = {{1, 1, 2, 2}, {0, 2, 1, 3}, {2, 3, 2, 3}};
    int i, j, t;

    rs2_build(g, 3, 4, S);
    for (i = 0; i <= 3; i++)
        for (j = 0; j <= 4; j++)
            printf("%ld%c", S[i][j], j < 4 ? ' ' : '\n');
    for (t = 0; t < 3; t++)
        printf("rows %d..%d, cols %d..%d: %ld\n", q[t][0], q[t][2],
               q[t][1], q[t][3],
               rs2_query(S, q[t][0], q[t][1], q[t][2], q[t][3]));
    return 0;
}
